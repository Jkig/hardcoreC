#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "Assembler.h"
#include "Assembler_helpers.h"
#include "Dereks_Assembly.h"
#include "ISADef.h"
#include "processor.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"

typedef struct Variable {
  uint8_t size_bytes;
  uint64_t offset_bytes;// offset from the start of section .data.
} Variable;

typedef struct Label{
  uint64_t size_bytes;
  uint64_t offset_bytes;// offset from the start of section .text.
} Label;

constexpr std::string_view ascii = ".ascii";

constexpr std::array<std::pair<std::string_view, uint8_t>, 5> Directives{{
    {".byte", 1},
    {".qword", 2},
    {".hword", 4},
    {".word", 8},
    {ascii, 0},// this is special -> all 0 is variable or unknown
}};

constexpr uint8_t DirectiveSize(std::string_view key) noexcept {
    for (const auto& [k, v] : Directives) {
        if (k == key) {
            return v;
        }
    }
    return 0;
}

// AI written function
static absl::StatusOr<std::string> ParseAscii(std::string_view operand) {
  if (!operand.starts_with('"'))
    return absl::InternalError("Expected a quoted .ascii value");

  std::string bytes;
  for (std::string_view::size_type i = 1; i < operand.size(); ++i) {
    char ch = operand[i];
    if (ch == '"') {
      const auto trailing = operand.find_first_not_of(" \t\r", i + 1);
      if (trailing != std::string_view::npos && operand[trailing] != ';')
        return absl::InternalError("Unexpected text after .ascii value");
      return bytes;
    }
    if (ch == '\\') {
      if (++i == operand.size())
        break;
      switch (operand[i]) {
        case 'n': ch = '\n'; break;
        case 'r': ch = '\r'; break;
        case 't': ch = '\t'; break;
        case '0': ch = '\0'; break;
        case '"':
        case '\\': ch = operand[i]; break;
        default: return absl::InternalError("Unknown escape in .ascii value");
      }
    }
    bytes.push_back(ch);
  }
  return absl::InternalError("Unterminated .ascii value");
}

// This can handle an address or lable.
Instruction build_one_binary_instruction_address(std::string line,
    const absl::flat_hash_map<std::string, Variable>& variables,
    const absl::flat_hash_map<std::string, Label>& labels,
    const uint64_t DataOffset,
    const uint64_t TextOffset
  ) {

  std::string_view text = line;
  text.remove_prefix(1); 
  const auto mnemonic_end = text.find(' ');
  if (text.substr(0, mnemonic_end) != MNEMONIC_MOV ||
      mnemonic_end == std::string_view::npos)
    return build_one_binary_instruction(line.c_str());
  text = text.substr(0, text.find(';'));
  if (!text.contains('&'))
    return build_one_binary_instruction(line.c_str());

  const auto address_start = text.find('&');
  const auto address_end = text.find_first_of(" \t", address_start);
  const std::string symbol(text.substr(address_start + 1,
      address_end == std::string_view::npos ? std::string_view::npos
                                           : address_end - address_start - 1));

  uint64_t address;
  if (const auto variable = variables.find(symbol); variable != variables.end()) {
    address = DataOffset + variable->second.offset_bytes;
  } else if (const auto label = labels.find(symbol); label != labels.end()) {
    address = TextOffset + label->second.offset_bytes;
  } else {
    fprintf(stderr, "Unknown address symbol: %s\n", symbol.c_str());
    return {};
  }

  line.replace(address_start + 1, symbol.size() + 1, std::to_string(address));
  return build_one_binary_instruction(line.c_str());
}

static void PrintSymbols(
    const absl::flat_hash_map<std::string, Variable>& variables,
    const absl::flat_hash_map<std::string, Label>& labels,
    uint64_t data_offset, uint64_t text_offset) {
  struct Row {
    std::string_view name;
    uint64_t offset;
    uint64_t absolute_offset;
    uint64_t size;
  };

  constexpr std::size_t tab_width = 8;
  std::size_t name_tab_stop = 1;
  std::size_t offset_tab_stop = 1;
  std::size_t absolute_tab_stop = 1;
  auto sorted_rows = [&](const auto& symbols, uint64_t section_offset) {
    std::vector<Row> rows;
    rows.reserve(symbols.size());
    for (const auto& [name, symbol] : symbols) {
      const uint64_t absolute_offset = section_offset + symbol.offset_bytes;
      rows.push_back({name, symbol.offset_bytes, absolute_offset, symbol.size_bytes});
      name_tab_stop = std::max(name_tab_stop, (name.size() + 1) / tab_width + 1);
      const auto offset_width =
          sizeof("offset_bytes=") - 1 + std::to_string(symbol.offset_bytes).size();
      offset_tab_stop = std::max(offset_tab_stop, offset_width / tab_width + 1);
      const auto absolute_width =
          sizeof("absolute_offset_bytes=") - 1 + std::to_string(absolute_offset).size();
      absolute_tab_stop = std::max(absolute_tab_stop, absolute_width / tab_width + 1);
    }
    std::sort(rows.begin(), rows.end(), [](const Row& left, const Row& right) {
      return std::tie(left.offset, left.name) < std::tie(right.offset, right.name);
    });
    return rows;
  };

  const auto data_rows = sorted_rows(variables, data_offset);
  const auto text_rows = sorted_rows(labels, text_offset);
  auto print_section = [&](std::string_view heading, const std::vector<Row>& rows) {
    std::cout << heading << '\n';
    for (const auto& [name, offset, absolute_offset, size] : rows) {
      const std::string offset_text = "offset_bytes=" + std::to_string(offset);
      const std::string absolute_text =
          "absolute_offset_bytes=" + std::to_string(absolute_offset);
      std::cout << name << ':'
                << std::string(name_tab_stop - (name.size() + 1) / tab_width, '\t')
                << offset_text
                << std::string(offset_tab_stop - offset_text.size() / tab_width, '\t')
                << absolute_text
                << std::string(absolute_tab_stop - absolute_text.size() / tab_width, '\t')
                << "size_bytes=" << size << '\n';
    }
  };

  print_section(".data", data_rows);
  std::cout << '\n';
  print_section(".text", text_rows);
}

bool IsInstruction(std::string_view line) {
  if (line.empty() || line.front() != '\t') return false;

  line.remove_prefix(1);
  const std::string_view token = line.substr(0, line.find(' '));
  for (std::string_view mnemonic : INSTRUCTION_NAMES) {
    if (token == mnemonic) return true;
  }
  return false;
}

absl::StatusOr<absl::flat_hash_map<std::string, Variable>> ParseData(std::istream &dasm, std::ostream &binary) {
  absl::flat_hash_map<std::string, Variable> variables;

  std::string line;
  bool DataSectionFound = false;
  while (std::getline(dasm, line)) {
    if (line.starts_with(".section")) {
      if (!line.contains(".data")) {
        return absl::InternalError("Not in data section??");
      } else {
        DataSectionFound = true;
        break;
      }
    }
  }
  if (!DataSectionFound) return absl::InternalError("No data section??");

  uint64_t current_offset = 0;
  std::string current_name;
  Variable variable;
  while (std::getline(dasm, line)) {
    if (line.starts_with(".section")) break;
    if (line.empty()) continue;
    if (line.starts_with(";")) continue;
    if (line.starts_with("\t;")) continue;

    if (!line.starts_with("\t")) {
      // must be starig a new variable
      if (!line.contains(":")) return absl::InternalError("Line not parsable, " + line);
      variable.size_bytes = 0;
      variable.offset_bytes = 0;
      current_name = line.substr(0,line.find(':'));
    } else {
      const std::string::size_type separator = line.find_first_of(" \t", 1);
      const std::string directive = line.substr(1, separator - 1);
      const std::string::size_type value_start =
          separator == std::string::npos
              ? std::string::npos
              : line.find_first_not_of(" \t", separator);
      if (value_start == std::string::npos || line[value_start] == ';')
        return absl::InternalError("Missing value for directive: " + directive);
      int size = DirectiveSize(directive);
      if (size == 0){
        if(directive == ascii) {
          const absl::StatusOr<std::string> bytes =
              ParseAscii(std::string_view(line).substr(value_start));
          if (!bytes.ok())
            return bytes.status();
          if (bytes->size() > UINT8_MAX)
            return absl::InternalError(".ascii value exceeds the maximum variable size");
          binary.write(bytes->data(), bytes->size());
          if (!binary)  return absl::InternalError("Failed to write ascii to binary output file");
          variable.size_bytes = static_cast<uint8_t>(bytes->size());
          variable.offset_bytes = current_offset;
          variables[current_name] = variable;
          current_offset += bytes->size();
        } else {
          return absl::InternalError("Unknown directive: " + directive);
        }
      } else {
        const std::string value =
            line.substr(value_start, line.find_first_of(" \t;\r", value_start) - value_start);
        variable.size_bytes = size;
        variable.offset_bytes = current_offset;
        current_offset += size;

        // write bytes to the buffer
        if (value[0] == '-') {
          int64_t val = 0;
          std::from_chars_result result = std::from_chars(
            value.data(), 
            value.data() + value.size(), 
            val
          );
          if (!(result.ec == std::errc())) return absl::InternalError("Failed to read value");
          binary.write(reinterpret_cast<const char *>(&val), size);
        } else {
          uint64_t val = 0;
          std::from_chars_result result = std::from_chars(
            value.data(), 
            value.data() + value.size(), 
            val
          );
          if (!(result.ec == std::errc())) return absl::InternalError("Failed to read value");
          binary.write(reinterpret_cast<const char *>(&val), size);
        }

        variables[current_name] = variable;
      }
    }
  } 

  return variables;
}

absl::StatusOr<absl::flat_hash_map<std::string, Label>> LabelSizes(std::istream &dasm) {
  absl::flat_hash_map<std::string, Label> labels;

  std::string line;
  bool first_label = false;
  uint64_t current_offset = 0;
  uint64_t total_offset = 0;
  std::string current_name;
  Label label;
  bool at_section_start = true;
  while (std::getline(dasm, line)) {
    if (line.starts_with(".section")) {
      if (!at_section_start) break;
      if (!line.contains(".text"))
        return absl::InternalError("Not in text section??");
      at_section_start = false;
      continue;
    }
    if (line.empty()) continue;
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos || line[first] == ';') continue;
    at_section_start = false;

  
    if (!line.starts_with("\t")) {
      if (first_label) {
        labels[current_name] = label;
      }

      if (!line.contains(":")) return absl::InternalError("Line not parsable, " + line);
      label.size_bytes = 0;
      label.offset_bytes = total_offset;
      current_name = line.substr(0,line.find(':'));
      first_label = true;
    } else {
      if (!IsInstruction(line)) continue;
      label.size_bytes += sizeof(Instruction);
      total_offset += sizeof(Instruction);
    }
  }
  if (first_label) {
    labels[current_name] = label;
  }

  return labels;
}


absl::StatusOr<absl::flat_hash_map<std::string, Label>> ParseLabel(
    std::istream &dasm,
    std::ostream &binary,
    absl::flat_hash_map<std::string, Variable> variables,
    uint64_t VariablesOffset,
    uint64_t LabelsOffset,
    absl::flat_hash_map<std::string, Label> labels
  ) {

  const uint64_t data_offset = sizeof(uint64_t) * (INTERRUPT_COUNT + 1);
  uint64_t text_offset = data_offset;
  for (const auto& [name, variable] : variables)
    text_offset = std::max(text_offset,
                           data_offset + variable.offset_bytes + variable.size_bytes);

  std::string line;
  while (std::getline(dasm, line)) {
    if (!IsInstruction(line)) continue;

    const Instruction instruction =
        build_one_binary_instruction_address(line, variables, labels, data_offset, text_offset);
    if (instruction.opcode == INVALID) return absl::InternalError("Invalid instruction: " + line);

    binary.write(reinterpret_cast<const char *>(&instruction), sizeof instruction);
    if (!binary) return absl::InternalError("Failed to write instruction");
  }
  if (dasm.bad() || !dasm.eof()) return absl::InternalError("Failed to read assembly input");

  return labels;
}

// TODO:
// make sure no newlines at the start of the file. I should have an intermediate version that is more certain of structure -> no blanklines
// make sure all the secitons are present, and in the right order.
// only one tab in a line
bool ValidDasm(const char *filename) {
  // Check if the file has a .dasm extension
  const char *ext = strrchr(filename, '.');
  if (ext == NULL || strcmp(ext, ".dasm") != 0) {
    printf("File does not have a .dasm extension: %s\n", filename);
    return false;
  }

  std::ifstream file(filename);
  if (!file) {
    printf("Failed to open file: %s\n", filename);
    return false;
  }

  std::string line;
  while (std::getline(file, line)) {
    const std::string::size_type comment = line.find(';');
    if (comment != std::string::npos)
      line.resize(comment);
    if (line.size() >= MAX_ASM_LINE_LENGTH) {
      printf("Line exceeds maximum length of %d characters: %s\n",
             MAX_ASM_LINE_LENGTH, line.c_str());
      return false;
    }
  }
  if (file.bad() || !file.eof()) {
    printf("Failed to read file: %s\n", filename);
    return false;
  }
  return true;
}


static absl::Status assemble(const char *input_file, const char *output_file) {
  std::ifstream dasm(input_file);
  if (!dasm)
    return absl::InternalError(std::string("Failed to open input: ") + input_file);

  std::ofstream binary(output_file, std::ios::binary);
  if (!binary)
    return absl::InternalError(std::string("Failed to open output: ") + output_file);

  uint64_t INITIAL_STACK_POINTER_SIZE = sizeof(uint64_t);
  uint64_t INSTRUCTION_TABLE_SIZE = sizeof(uint64_t) * (INTERRUPT_COUNT);
  uint64_t DATA_SECTION_ABS_OFFSET = INITIAL_STACK_POINTER_SIZE + INSTRUCTION_TABLE_SIZE;
  binary.seekp(DATA_SECTION_ABS_OFFSET, std::ios::beg);


  const absl::StatusOr<absl::flat_hash_map<std::string, Variable>> data_or =
      ParseData(dasm, binary);
  if (!data_or.ok()) {
    return data_or.status();
  }
  absl::flat_hash_map<std::string, Variable> variables = *std::move(data_or);

  const std::streampos startLabel = dasm.tellg();
  if (startLabel == std::streampos{-1}) {
    return absl::InternalError("tellg failed");
  }

  uint64_t DataSize = 0;
  for (const auto& [name, variable] : variables) DataSize += variable.size_bytes;
  uint64_t TEXT_ABS_OFFSET = DATA_SECTION_ABS_OFFSET + DataSize;
  if ((TEXT_ABS_OFFSET) != binary.tellp()) return absl::InternalError("Wrong size after vairables?");

  const absl::StatusOr<absl::flat_hash_map<std::string, Label>> label_sizes_or = LabelSizes(dasm);
  if (!label_sizes_or.ok()) return label_sizes_or.status();
  absl::flat_hash_map<std::string, Label> labels = *std::move(label_sizes_or);

  uint64_t TextSize = 0;
  for (const auto& [name, labels] : labels) TextSize += labels.size_bytes;

  PrintSymbols(variables, labels, DATA_SECTION_ABS_OFFSET, TEXT_ABS_OFFSET);

  dasm.clear();
  dasm.seekg(startLabel);


  const absl::StatusOr<absl::flat_hash_map<std::string, Label>> label_or =
      ParseLabel(dasm, binary, variables, DATA_SECTION_ABS_OFFSET, DATA_SECTION_ABS_OFFSET + DataSize, labels);
  if (!label_or.ok()) {
    return label_or.status();
  }
  if ((TEXT_ABS_OFFSET + TextSize) != binary.tellp()) return absl::InternalError("Wrong size after labels?");

  // TODO: am I off by one on the stack pointer? is it one less. its only wasting one word? but feels odd if its wrong.
  const uint64_t start_of_stack = TEXT_ABS_OFFSET + TextSize;
  binary.seekp(0, std::ios::beg);
  binary.write(reinterpret_cast<const char*>(&start_of_stack), sizeof start_of_stack);
  if (!binary) return absl::InternalError("Failed to write stack pointer");

  const uint64_t entry_address = labels["_start"].offset_bytes + TEXT_ABS_OFFSET;
  binary.seekp(sizeof(uint64_t), std::ios::beg);
  binary.write(reinterpret_cast<const char*>(&entry_address), sizeof entry_address);
  if (!binary) return absl::InternalError("Failed to write program entry / reset vector");

  binary.close();
  if (!binary)
    return absl::InternalError("Failed to close binary output");
  return absl::OkStatus();
}


int main(int argc, char *argv[]) {
  // Goes from .dasm (Derek's assembly) file to a binary file
  // TODO: think about how I do the increment instruction for when I move in
  // larget than 32 bit immediates, basically its just 2 instructions, not
  // too complicated, just have to increment the running offset
  // take a file name etc..
  const char *input_file = NULL;
  const char *output_file = NULL;
  bool include_stdlib = false;

  int i = 1; // skip argv[0]

  while (i < argc) {
    char *arg = argv[i];

    if (strcmp(arg, "-o") == 0) {
      i++;
      if (i < argc) {
        output_file = argv[i];
      } else {
        printf("Usage: %s <file_name>.c -o <binary_file_name>\n",
            argv[0]);
        return 1;
      }
    } else if (strcmp(arg, "--include_stdlib") == 0) {
      include_stdlib = true;
    } else {
      // assume it's the input file
      if (input_file == NULL) {
        input_file = arg;
      } else {
        printf("Unknown argument: %s\n", arg);
        return 1;
      }
    }
    i++;
  }

  if (input_file == NULL || output_file == NULL) {
    printf("File names not set\n");
    printf("   input_file: %s\n   output_file: %s\n",
        input_file ? input_file : "NULL",
        output_file ? output_file : "NULL");
    return 1;
  }

  if (ValidDasm(input_file) == false) {
    printf("Invalid dasm file: %s\n", input_file);
    return 1;
  }

  struct TemporaryFile {
    std::string name;
    bool created = false;
    ~TemporaryFile() {
      if (created) std::remove(name.c_str());
    }
  } temporary;

  if (include_stdlib) {
    const std::string input_name = input_file;
    const auto slash = input_name.find_last_of('/');
    const auto basename = slash == std::string::npos ? 0 : slash + 1;
    temporary.name = input_name.substr(0, basename) + "." +
        input_name.substr(basename, input_name.size() - basename - 5) +
        "_assembler_tmp.dasm";

    std::ifstream input(input_file);
    std::ifstream stdlib("testFiles/stdlib.dasm");
    if (!input || !stdlib) {
      fprintf(stderr, "Failed to open input or testFiles/stdlib.dasm\n");
      return 1;
    }
    std::ofstream combined(temporary.name, std::ios::out | std::ios::noreplace);
    if (!combined) {
      fprintf(stderr, "Failed to create temporary file: %s\n", temporary.name.c_str());
      return 1;
    }
    temporary.created = true;
    bool inserted = false;
    std::string line;
    while (std::getline(input, line)) {
      combined << line << '\n';
      if (!inserted && line.starts_with(".section") && line.contains(".text")) {
        while (std::getline(stdlib, line)) combined << line << '\n';
        inserted = true;
      }
    }
    combined.close();
    if (!inserted || input.bad() || stdlib.bad() || !combined) {
      fprintf(stderr, "Failed to insert standard library into .text section\n");
      return 1;
    }
    input_file = temporary.name.c_str();
    if (!ValidDasm(input_file)) {
      fprintf(stderr, "Invalid combined dasm file: %s\n", input_file);
      return 1;
    }
  }

  const absl::Status status = assemble(input_file, output_file);
  if (!status.ok()) {
    fprintf(stderr, "%s\n", status.ToString().c_str());
    return 1;
  }

  return 0;
}

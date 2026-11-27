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

static void PrintSymbols(
    const absl::flat_hash_map<std::string, Variable>& variables,
    const absl::flat_hash_map<std::string, Label>& labels) {
  struct Row {
    std::string_view name;
    uint64_t offset;
    uint64_t size;
  };

  constexpr std::size_t tab_width = 8;
  std::size_t name_tab_stop = 1;
  std::size_t offset_tab_stop = 1;
  auto sorted_rows = [&](const auto& symbols) {
    std::vector<Row> rows;
    rows.reserve(symbols.size());
    for (const auto& [name, symbol] : symbols) {
      rows.push_back({name, symbol.offset_bytes, symbol.size_bytes});
      name_tab_stop = std::max(name_tab_stop, (name.size() + 1) / tab_width + 1);
      const auto offset_width =
          sizeof("offset_bytes=") - 1 + std::to_string(symbol.offset_bytes).size();
      offset_tab_stop = std::max(offset_tab_stop, offset_width / tab_width + 1);
    }
    std::sort(rows.begin(), rows.end(), [](const Row& left, const Row& right) {
      return std::tie(left.offset, left.name) < std::tie(right.offset, right.name);
    });
    return rows;
  };

  const auto data_rows = sorted_rows(variables);
  const auto text_rows = sorted_rows(labels);
  auto print_section = [&](std::string_view heading, const std::vector<Row>& rows) {
    std::cout << heading << '\n';
    for (const auto& [name, offset, size] : rows) {
      const std::string offset_text = "offset_bytes=" + std::to_string(offset);
      std::cout << name << ':'
                << std::string(name_tab_stop - (name.size() + 1) / tab_width, '\t')
                << offset_text
                << std::string(offset_tab_stop - offset_text.size() / tab_width, '\t')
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
  std::getline(dasm, line);
  if (line.starts_with(".section")) {
    if (!line.contains(".data")) {
      return absl::InternalError("Not in data section??");
    }
  }

  uint64_t current_offset = 0;
  std::string current_name;
  Variable variable;
  while (std::getline(dasm, line)) {
    if (line.starts_with(".section")) break;
    if (line.empty()) continue;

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
    absl::flat_hash_map<std::string, Label> labels
  ) {

  std::string line;
  while (std::getline(dasm, line)) {
    if (line.size() < 2)
      continue;

    const Instruction instruction = build_one_binary_instruction(line.c_str());
    binary.write(reinterpret_cast<const char *>(&instruction), sizeof instruction);
    if (!binary)
      return absl::InternalError("Failed to write instruction");
  }
  if (dasm.bad() || !dasm.eof())
    return absl::InternalError("Failed to read assembly input");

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

////////////////////////////////////////////////////////////////////////////////
// I'll be changin this
  // To start, super limited version
  // I'm using the stack yet, but I'll put it far out
  uint64_t placeholder = sizeof(uint64_t) * 100;
  binary.write(reinterpret_cast<const char *>(&placeholder), sizeof placeholder);

  // TODO: once I have the label, I should be putting this somewhere else -> I've got dif`
  // hardcode _start right after vector table, and have reset vector point
  // there
  placeholder = sizeof(uint64_t) * (INTERRUPT_COUNT + 1);
  binary.write(reinterpret_cast<const char *>(&placeholder), sizeof placeholder);

  placeholder = 0; // clear out the rest of the vector table
  for (uint8_t i = 0; i < INTERRUPT_COUNT - 1 - 2; i++) {
    binary.write(reinterpret_cast<const char *>(&placeholder), sizeof placeholder);
  }

  // TODO: removeme
  // just writing some stuff to the binary so I can see its working right
  constexpr char text[] = "programmed!!Hi!!";
  binary.write(text, sizeof text - 1);
  if (!binary)
    return absl::InternalError("Failed to write binary header");
////////////////////////////////////////////////////////////////////////////////
  uint64_t DATA_SECTION_ABS_OFFSET = sizeof()


  // Start writing after vector table, I'm hardcoding start to go here.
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

  const absl::StatusOr<absl::flat_hash_map<std::string, Label>> label_sizes_or =
      LabelSizes(dasm);
  if (!label_sizes_or.ok()) {
    return label_sizes_or.status();
  }
  absl::flat_hash_map<std::string, Label> labels = *std::move(label_sizes_or);

  PrintSymbols(variables, labels);
  return absl::OkStatus();

  dasm.clear();
  dasm.seekg(startLabel);


  const absl::StatusOr<absl::flat_hash_map<std::string, Label>> label_or =
      ParseLabel(dasm, binary, variables, labels);
  if (!label_or.ok()) {
    return label_or.status();
  }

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

  const absl::Status status = assemble(input_file, output_file);
  if (!status.ok()) {
    fprintf(stderr, "%s\n", status.ToString().c_str());
    return 1;
  }

  return 0;
}

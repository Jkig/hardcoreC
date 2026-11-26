#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "Assembler.h"
#include "Assembler_helpers.h"
#include "ISADef.h"
#include "processor.h"

#include <fstream>
#include <string>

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


absl::StatusOr<absl::flat_hash_map<std::string, Variable>> ParseData(std::istream &, std::ostream &) {
  absl::flat_hash_map<std::string, Variable> variables;

  return variables;
}

absl::StatusOr<absl::flat_hash_map<std::string, Label>> ParseLabel(std::istream &dasm, std::ostream &binary) {
  absl::flat_hash_map<std::string, Label> labels;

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

  // TODO: once I have the lable, I should be putting this somewhere else -> I've got dif`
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



  // Start writing after vector table, I'm hardcoding start to go here.
  const absl::StatusOr<absl::flat_hash_map<std::string, Variable>> data_or =
      ParseData(dasm, binary);
  if (!data_or.ok()) {
    return data_or.status();
  }
  absl::flat_hash_map<std::string, Variable> labels = *std::move(data_or);


  const absl::StatusOr<absl::flat_hash_map<std::string, Label>> label_or =
      ParseLabel(dasm, binary);
  if (!label_or.ok()) {
    return label_or.status();
  }
  // I shouldn't actually need the lables after this, I have written all the binary to the file already...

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

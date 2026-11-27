// If you are exploring, this is the place to start, this is what you can use
// to write your .dasm programs
#ifndef DEREKS_ASSEMBLY_H
#define DEREKS_ASSEMBLY_H
#include "Assembler.h"
#include "processor.h"

/*******************************************************************************
 See .dasm files in testFiles for example usage
 See binaryDef_and_usage.md for the "reference maual"
 ******************************************************************************/

////////////////////////////////////////////////////////////////////////////////
// Strings
////////////////////////////////////////////////////////////////////////////////
static const char MNEMONIC_NOOP[] = "noop";
static const char MNEMONIC_LOAD[] = "load";
static const char MNEMONIC_STORE[] = "store";
static const char MNEMONIC_B[] = "b";
static const char MNEMONIC_BEQ[] = "beq";
static const char MNEMONIC_BNEQ[] = "bneq";
static const char MNEMONIC_MOV[] = "mov";
static const char MNEMONIC_CMP[] = "cmp";
static const char MNEMONIC_ADD[] = "add";
static const char MNEMONIC_SUB[] = "sub";
static const char MNEMONIC_MUL[] = "mul";
static const char MNEMONIC_DIV[] = "div";
static const char MNEMONIC_MOD[] = "mod";
static const char MNEMONIC_LSH[] = "lsh";
static const char MNEMONIC_RSH[] = "rsh";
static const char MNEMONIC_AND[] = "and";
static const char MNEMONIC_OR[] = "or";
static const char MNEMONIC_XOR[] = "xor";
static const char MNEMONIC_SYSC[] = "sysc";

static const char *const INSTRUCTION_NAMES[] = {
  MNEMONIC_NOOP,
  MNEMONIC_LOAD,
  MNEMONIC_STORE,
  MNEMONIC_B,
  MNEMONIC_BEQ,
  MNEMONIC_BNEQ,
  MNEMONIC_SYSC,
  MNEMONIC_MOV,
  MNEMONIC_CMP,
  MNEMONIC_ADD,
  MNEMONIC_SUB,
  MNEMONIC_MUL,
  MNEMONIC_DIV,
  MNEMONIC_MOD,
  MNEMONIC_LSH,
  MNEMONIC_RSH,
  MNEMONIC_AND,
  MNEMONIC_OR,
  MNEMONIC_XOR,
};

////////////////////////////////////////////////////////////////////////////////
// Register names
////////////////////////////////////////////////////////////////////////////////

static const char REGISTER_NAME_PC[] = "pc";
static const char REGISTER_NAME_SP[] = "sp";
static const char REGISTER_NAME_STATUS[] = "status";
static const char REGISTER_NAME_GP[] = "gp";

static const StringToInt REGISTER_NAMES[] = {
  {REGISTER_NAME_PC, REG_PC},
  {REGISTER_NAME_SP, REG_SP},
  {REGISTER_NAME_STATUS, REG_STATUS},
  {REGISTER_NAME_GP, GP_REGISTERS_OFFSET},
};


////////////////////////////////////////////////////////////////////////////////
// Instructions
////////////////////////////////////////////////////////////////////////////////

static const StringToInt direct_opcodes[] = {
  {MNEMONIC_NOOP, NOOP},
  {MNEMONIC_LOAD, LOAD},
  {MNEMONIC_STORE, STORE},
  {MNEMONIC_B, B},
  {MNEMONIC_BEQ, BEQ},
  {MNEMONIC_BNEQ, BNEQ}, // TODO: I think I want to get rid of this, I'm keeping
                         // it streamlined
  {MNEMONIC_SYSC, SYSC},
};

/* All instructions after this are really multiple opcodes, I'll call them
 * variations
 *  For example, you can move an immediate value into some destination
 *  register, or you can move some the contents of some other register into
 *  the destination register
 *
 * Variations opcode numbers will always start with src, then immediate
 */
static const StringToInt mov[] = {
  {MNEMONIC_MOV, MOV_REG},
  // Mov has 3 variations, src -> dst, immediate to lowhalf of dst or
  // highhalf of dst
};

static const StringToInt cmp[] = {
  {MNEMONIC_CMP, CMP_SRC},
};

static const StringToInt arithmetic_instruction_to_opcode[] = {
  {MNEMONIC_ADD, ADD_SRC_SRC},
  {MNEMONIC_SUB, SUB_SRC_SRC},
  {MNEMONIC_MUL, MUL_SRC_SRC},
  {MNEMONIC_DIV, DIV_SRC_SRC},
  {MNEMONIC_MOD, MOD_SRC_SRC},
  {MNEMONIC_LSH, LSH_SRC_SRC},
  {MNEMONIC_RSH, RSH_SRC_SRC},
  {MNEMONIC_AND, AND_SRC_SRC},
  {MNEMONIC_OR, OR_SRC_SRC},
  {MNEMONIC_XOR, XOR_SRC_SRC},
};

static_assert(
    sizeof(INSTRUCTION_NAMES) / sizeof(INSTRUCTION_NAMES[0]) ==
        (sizeof(direct_opcodes) + sizeof(mov) + sizeof(cmp) +
         sizeof(arithmetic_instruction_to_opcode)) / sizeof(StringToInt),
    "Mnemonic count must match the combined opcode table size");

#endif // DEREKS_ASSEMBLY_H

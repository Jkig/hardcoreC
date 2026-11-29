// this isn't too bad
//64 bit architecture
#include <stdbool.h>
#include <pthread.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdalign.h>
#include <string.h>
#include <time.h>

#include "Assembler.h"
#include "Assembler_helpers.h"
#include "ISADef.h"
#include "os_like_stuff.h"
#include "processor.h"

// I'll only have 2 real syscalls, in/out, this program can catch them, in and
// out through the console that I'm actually using
// Could trigger interrupts manually from annother thread later


// External globals
extern instruction instruction_table[OPCODE_COUNT];


// Globals
CPU cpu;
alignas(8) uint8_t ram[RAM_SIZE_BYTES];
uint64_t interrupt_signals;
pthread_mutex_t interrupt_mutex = PTHREAD_MUTEX_INITIALIZER;  // bit field
uint64_t *vtable_start = (uint64_t *) (uint64_t) &ram[8];
uint64_t program_return = 0;
// TODO: I think I'll set up a convention that at the end of a program I read
// one of the GPs, for some status


bool print_execute_instruction = false;


void print_regs() {
  printf("   PC:   0x%016lx  SP:  0x%016lx\n", cpu.pc,
      cpu.sp);
  printf("   Status: 0x%016lx\n\n", cpu.status);
  for (uint8_t i = 0; i < GENERAL_PURPOSE_REGISTER_COUNT / 2; i++) {
    // I don't need to see everything
    printf("\tgp[%d]:\t0x%016lx\t%ld\n", i, cpu.gp[i],
        cpu.gp[i]);
  }
  printf("\n");
}


static bool interrupt_listener_running = true;

static bool listener_running(void) {
  pthread_mutex_lock(&interrupt_mutex);
  bool running = interrupt_listener_running;
  pthread_mutex_unlock(&interrupt_mutex);
  return running;
}

static void *listen_for_interrupts(void *unused) {
  int fd = *(int *)unused;

  char line[64];
  size_t length = 0;
  struct pollfd input = {fd, POLLIN, 0};
  while (listener_running()) {
    if (poll(&input, 1, 100) <= 0)
      continue;

    char ch;
    while (listener_running() && read(fd, &ch, 1) == 1) {
      if (ch == '\n') {
        line[length] = '\0';
        uint64_t mask = strtoull(line, NULL, 16);
        pthread_mutex_lock(&interrupt_mutex);
        interrupt_signals |= mask;
        pthread_mutex_unlock(&interrupt_mutex);
        length = 0;
      } else if (length < sizeof(line) - 1) {
        line[length++] = ch;
      }
    }
  }

  close(fd);
  return NULL;
}

void executeInterrupts() {
  // lowest will be highest priority if there are multiple, so lowest
  // address in the vector table first
  // Its a bare metal program, so the user gets to define the interrupts,
  // but I have to do the work to context switch here (like hardware would)
  
  // Set up for the context switch, I don't have to do it in .dasm, "the
  // hardware does it"
  // Just dump the registers on the stack and restore, its actually easier
  // than normal

  for (uint8_t voffset = 0; voffset < INTERRUPT_COUNT; voffset++) {
    while (true) {
      pthread_mutex_lock(&interrupt_mutex);
      bool pending = (interrupt_signals & ((uint64_t)1 << voffset)) != 0;
      interrupt_signals &= ~((uint64_t)1 << voffset);
      pthread_mutex_unlock(&interrupt_mutex);
      if (!pending) break;
      // Turn off the interrupt that triggered this, move this into the
      // interrupt implementetion if its ever needed to not happen
      if (voffset <= SYSTICK)
        // bare metal interrupts, allow programmer to specify
        cpu.pc = vtable_start[voffset];
      else
        // OS would catch these, but right now I'm implemeintg them in
        // a way that feels like hw?
        interrupt(voffset);
      // Technically this means I've left most of the vector table
      // unreachable, that's fine, I have way more interrupts than I need
    }
    // then execute until it returns? this still needs work
  }
  // Switch context back
}

void checkForAndExecuteInterrupts() {
  pthread_mutex_lock(&interrupt_mutex);
  bool pending_interrupts = interrupt_signals != 0;
  pthread_mutex_unlock(&interrupt_mutex);
  while (pending_interrupts) {
    executeInterrupts();
    pthread_mutex_lock(&interrupt_mutex);
    pending_interrupts = interrupt_signals != 0;
    pthread_mutex_unlock(&interrupt_mutex);
  }
}

void execute() {
  InstructionBits raw_instruction = {0};
  if (cpu.pc >= (uint64_t) &ram[RAM_SIZE_BYTES]) {
    printf("Congrats on the segfault!\n");
    printf("Tried to access an instruction outside of ram\n");
  }
  memcpy(&raw_instruction.raw, &ram[cpu.pc], sizeof(Instruction));
  if (print_execute_instruction) print_instruction(raw_instruction.ins);
  // I/O is a bit special, but I just put it in here
  instruction_table[raw_instruction.ins.opcode]();
}

size_t load_file_to_ram(const char *filename) {
  FILE *file = fopen(filename, "rb");
  if (!file) {
    perror("fopen");
    return 0;
  }

  size_t bytes_read = fread(ram, 1, RAM_SIZE_BYTES, file);

  if (ferror(file)) {
    perror("fread");
    fclose(file);
    return 0;
  }

  fclose(file);
  return bytes_read;
}

program_actions debug(bool allow_dasm) {
  // TODO: if in --dasm mode without a file, no skipping should be allowed,
  // the user can only run what they've written interactively

  // TODO: latere I'll implement a lot larger debug mode, but for now just
  // step, print registers, and
  // adding a full on GDB isn't absolutely crazy hard. For now just print a
  // list of addresses for the functions, expand it later
  
  // I think I want a couple levels of debuging, one for later is more for
  // debugging C, and I want to be able to place anything in any register.
  program_actions action = CONTINUE_PROGRAM;
  printf(".");
  char command[MAX_ASM_LINE_LENGTH];
  if (!fgets(command, sizeof(command), stdin))
    return END_PROGRAM;
  command[strcspn(command, "\r\n")] = '\0';

  switch (command[0]) {
    case 'P':
      print_regs();
      action = SKIP_INSTRUCTION;
      break;
    case 'p':
      // read address from user and print the contents of that address in
      // RAM
      printf("Enter address to print: ");
      unsigned long long addr;
      if (!fgets(command, sizeof(command), stdin) ||
          sscanf(command, "%llx", &addr) != 1) {
        action = SKIP_INSTRUCTION;
        break;
      }
      printf("Contents at address %016lx: %016lx\n", addr,
          *(uint64_t *)(&ram[addr]));
      action = SKIP_INSTRUCTION;
      break;
    case '\0':
    case 's':
      // Step through the next instruction
      break;
    case 'r':
      // print register states
      break;
    case 'k':
      // terminate program
      action = END_PROGRAM;
      break;
    case '>':
      if (!allow_dasm) {
        printf("not allowed to run dasm right now\n");
        break;
      }

      InstructionBits next_instruction = {0};
      next_instruction.ins = build_one_binary_instruction(&command[1]);
      if (next_instruction.raw == 0) {
        printf("Invalid command\n");
        break;
      }

      cpu.pc = 0;
      memcpy(&ram[cpu.pc], &next_instruction.raw,
          sizeof(Instruction));
      break;
    default:
      break;
  }
  printf("\n");
  return action;
}


int main(int argc, char *argv[]) {
  if (argc < 2) {
    fprintf(stderr,
        "Usage: %s <binary_filename> --[options debug|dasm]\n",
        argv[0]);
    return 1;
  }

  bool debug_mode = false;
  bool dasm_interpereter = false;
  if (argc > 2) {
    if (strcmp(argv[2], "--debug") == 0) {
      printf("Starting in --debug mode. Able to step through instructions and print registers\n");
      print_execute_instruction = true;
      debug_mode = true;
    } else if (strcmp(argv[2], "--dasm") == 0) {
      printf("Starting in --dasm mode. Able to step through instructions and print registers, or execute assembly commands interactively\n");
      print_execute_instruction = true;
      debug_mode = true;
      dasm_interpereter = true;
    } else {
      fprintf(stderr, "Unknown option: %s\n", argv[2]);
      fprintf(stderr,
          "Usage: %s <binary_filename> --[options debug|dasm]\n"
          "Provide the name of a binary file and optionally enable "
          "debug mode",
          argv[0]);
      return 1;
    }
  }

  // Allow no binary file, just run the dasm interpereter
  if (strcmp(argv[1], "--dasm") == 0) {
    print_execute_instruction = true;
    debug_mode = true;
    dasm_interpereter = true;
    printf("Running in dasm interpereter mode, no binary file will be "
        "loaded into RAM\n");
  } else {
    ssize_t loaded = load_file_to_ram(argv[1]);
    if (loaded == 0 && !dasm_interpereter) {
      fprintf(stderr,
          "Failed to load file into RAM\n"
          "Empty binary file or read error\n");
      return 1;
    } else if (loaded != 0 && dasm_interpereter) {
      printf("No binary file loaded, but running in dasm interpereter "
          "mode, so this is fine\n");
    }
  }

  memcpy(&cpu.sp, &ram[0], sizeof(uint64_t));
  memcpy(&cpu.pc, &ram[sizeof(uint64_t)], sizeof(uint64_t));

  const char *interrupt_path = "/tmp/dereks_interrupt";
  if (mkfifo(interrupt_path, 0600) != 0 && errno != EEXIST) {
    perror("mkfifo /tmp/dereks_interrupt");
    return 1;
  }
  struct stat interrupt_file;
  if (stat(interrupt_path, &interrupt_file) != 0 || !S_ISFIFO(interrupt_file.st_mode)) {
    fprintf(stderr, "%s must be a named pipe\n", interrupt_path);
    return 1;
  }
  int interrupt_fd = open(interrupt_path, O_RDWR | O_NONBLOCK);
  if (interrupt_fd < 0) {
    perror("open /tmp/dereks_interrupt");
    return 1;
  }
  pthread_t interrupt_thread;
  int thread_error = pthread_create(&interrupt_thread, NULL, listen_for_interrupts, &interrupt_fd);
  if (thread_error != 0) {
    fprintf(stderr, "pthread_create: %s\n", strerror(thread_error));
    close(interrupt_fd);
    return 1;
  }

  struct timespec start_time, end_time;
  clock_gettime(CLOCK_MONOTONIC, &start_time);

  while (true) {
    if (debug_mode) {
      program_actions action = debug(dasm_interpereter);
      if (action == SKIP_INSTRUCTION)
        continue;
      else if (action == END_PROGRAM)
        break;
    }

    checkForAndExecuteInterrupts();

    execute();
    if ((cpu.status & EXIT) != 0) break;
  }

  clock_gettime(CLOCK_MONOTONIC, &end_time);
  double elapsed_seconds = (end_time.tv_sec - start_time.tv_sec) +
      (end_time.tv_nsec - start_time.tv_nsec) / 1000000000.0;
  printf("Execution time: %.6f seconds\n", elapsed_seconds);

  pthread_mutex_lock(&interrupt_mutex);
  interrupt_listener_running = false;
  pthread_mutex_unlock(&interrupt_mutex);
  pthread_join(interrupt_thread, NULL);

  while (true && debug_mode) {
    printf("Program has exited, but you can still view the state with debugger\n");
    if (debug(false) == END_PROGRAM) break;
  }

  return program_return;
}

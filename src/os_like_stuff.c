#include "os_like_stuff.h"
#include "processor.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// External globals
extern uint64_t program_state;
extern uint64_t program_return;
extern CPU cpu;
extern uint8_t ram[RAM_SIZE_BYTES];

void interrupt(uint8_t interrupt_no) {
  if (interrupt_no != SOFTWARE_INTERRUPT_LOW_1) {
    printf("I've only implemented SOFTWARE_INTERRUPT_LOW_1 "
        "interrupts thus far");
    return;
  }

  uint64_t interrupt_sub_number     = cpu.gp[INTERRUPT_SUB_NUMBER];
  uint64_t interrupt_auxiliary_info = cpu.gp[INTERRUPT_AUX_NUMBER];
  uint64_t read_buff                = cpu.gp[INTERRUPT_POINTER_1];
  uint64_t write_buff               = cpu.gp[INTERRUPT_POINTER_2];

  if (interrupt_sub_number == READ) {
    if (interrupt_auxiliary_info == STD_IN) {
      // The serial adapter needs to know when to ask the user for input.
      const char *notify_fd = getenv("PROCESSOR_INPUT_NOTIFY_FD");
      if (notify_fd) {
        fflush(stdout);
        write(atoi(notify_fd), "R", 1);
      }
      char c;
      int i = 0;
      while ((c = getchar()) != '\n' && c != EOF) {
        if (i < 640 - 1) {
          ram[read_buff + i++] = (char)c;
        }
      }
      ram[read_buff + i++] = '\n';
      ram[read_buff + i++] = '\0';
    }
  } else if (interrupt_sub_number == WRITE) {
    if (interrupt_auxiliary_info == STD_OUT) {
      printf("> %s", &ram[write_buff]);
    }
  } else {
    printf("Not implemented");
    return;
  }
}

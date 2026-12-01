// syscall fuction needs to actually be implemented in assembly
// Either I give a syntax to inline assembly, or I have the compiler special case the syscall function
// I think I like giving an inline assembly syntax? perhaps >> at the start of the line??
// This will take some care
/*
// TODO: which are the real types for this?
// TODO: Should this only trigger SOFTWARE_INTERRUPT_LOW_1?
// Should this be elsewhere, described in tandum with the 
void syscall(uint8_t syscall_number, uint64_t subsyscall_number,
       char *input_buffer, uint64_t in_byte_count,
       char *output_buffer, uint64_t out_byte_count,
       int file_descripter)
/*
{
	mov gp1, syscall_number			; SOFTWARE_INTERRUPT_LOW_1 is the most commmon / only for now
	mov gp8, subsyscall_number			; for example, read / write syscall
	mov gp9, file_descripter			; set the fd (just std_out) 
	mov gp10, input_buffer				; set the buffer
	mov gp11, output_buffer				; set the buffer
	sysc gp1
}
*/

// the c standard library implementation
int printf(char *str) {
  syscall(SOFTWARE_INTERRUPT_LOW_1, WRITE, NULL, 0, str, 0, STD_OUT);
  return 0;
}

int print_var(int64_t value) {
  char str[64] = "";
  // convert the int to a string, simple stuff with // 10... This is a fun little old school coding game
  syscall(SOFTWARE_INTERRUPT_LOW_1, WRITE, NULL, 0, str, 0, STD_OUT);
  return 0;
}

int getLine(int64_t value) {
  syscall(SOFTWARE_INTERRUPT_LOW_1, READ, NULL, 0, str, 0, STD_IN);
  return 0;
}

// Thanks to leetcode, i've already written this (with better edge cases) in C myself a few years ago lol
// I chopped off some stuff like casting that I won't support
int myAtoi(char* s) {
  int curr = 0;
  int ans = 0;
  int index = 0;

  int started = 0;
  int negative = 0;

  while (s[index] != 0) {
    // not null which terminates string
    if (!started) {
      if (s[index] == ' '){
      }
      else if (s[index] == '-'){
        negative = true;
        if (s[index+1] > '9'|| s[index+1] < '0')
          return 0;
      }
      else if (s[index] == '+'){
        negative = false;
        if (s[index+1] > '9'|| s[index+1] < '0')
          return 0;
      }
      else if (s[index] <= '9' && s[index] >= '0') {
        started = true;
        curr = s[index] - '0';
      }
      else
        break;
    }
    else if (s[index] <= '9' && s[index] >= '0') {
      if (curr > 0x7FFFFFFFF){
        break;
      }
      curr *= 10;
      curr += s[index] - '0';
    }
    else
      break;// its started now we are outside this
    index++;
  }
  if (negative)
    curr *= -1;
  if (curr > 0x7FFFFFFF) {
    // max 32 bit
    return 0x7FFFFFFF;
  }
  if (curr < 0x80000000) {
    // max 32 bit negative
    return 0x80000000;
  }

  return curr;
}

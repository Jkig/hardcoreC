#include <stdlib>

void TEST_PRINTF() {
  printf("Hello, world!!");
  printf("__Hello, world!!\n");

  char *hi = "something";
  printf(hi);
}

void TEST_PRINT_VAR() {
  int counter = 0;
  print_var(counter);
  printf(", ");
  counter = counter + 1;
  print_var(counter);
  counter = -9;
  print_var(counter);
}

void TEST_GETLINE() {
  char *input_line;
  int size_read = 0;
  size_read = getLine(input_line);
  printf(input_line);
  printf(", size of input: ");
  print_var(size_read);
}

int main() {
  TEST_PRINTF();
  TEST_PRINT_VAR();
  TEST_GETLINE();
  return 0;
}

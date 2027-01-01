#include <stddef.h>

extern int write_dos(const char *data, size_t count);

int main(void) {
  static const char message[] = "Hello from C!\r\n";
  size_t count = sizeof(message) - 1;
  return write_dos(message, count) != (int)count;
}

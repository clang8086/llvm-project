// REQUIRES: i8086-target-arch
// RUN: %clang_builtins -ffreestanding -O2 %s %S/Inputs/start.s %librt -o %t.com
// RUN: %if !native-run %{ %run %t.com %}

#include <stdint.h>

static volatile uint32_t a = 0x80010003, b = 0x10005;
static volatile uint64_t x = 0xfedcba9876543210, y = 0x123456789;
static volatile unsigned shift;

int main(void) {
  if (a * b != 0x8008000f || a / b != 0x7ffe || a % b != 0x800d)
    return 1;
  if (a << shift != a || a >> shift != a)
    return 2;
  shift = 17;
  if (a << shift != 0x60000 || a >> shift != 0x4000 ||
      (int32_t)a >> shift != -0x4000)
    return 3;
  if (x * y != 0xcccccccce1833a90 || x / y != 0xe0000000 ||
      x % y != 0x96543210)
    return 4;
  if ((int64_t)x / (int64_t)y != -0x1000000LL ||
      (int64_t)x % (int64_t)y != -0xabcdf0LL)
    return 5;
  shift = 37;
  if (x >> shift != 0x7f6e5d4 || __builtin_popcountll(x) != 32)
    return 6;
  int32_t result;
  if (!__builtin_mul_overflow((int32_t)a, 2, &result) || result != 0x20006)
    return 7;
  return 0;
}

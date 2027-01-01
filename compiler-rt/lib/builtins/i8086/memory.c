// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

// Freestanding memory routines for compiler-generated calls.
#include <stddef.h>
#include <stdint.h>

__attribute__((weak)) void *memcpy(void *dst, const void *src, size_t n) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  for (size_t i = 0; i < n; ++i)
    d[i] = s[i];
  return dst;
}

__attribute__((weak)) void *memmove(void *dst, const void *src, size_t n) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  // An overridden memcpy need not handle overlapping ranges.
  if ((uintptr_t)d < (uintptr_t)s) {
    for (size_t i = 0; i < n; ++i)
      d[i] = s[i];
    return dst;
  }
  while (n) {
    --n;
    d[n] = s[n];
  }
  return dst;
}

__attribute__((weak)) void *memset(void *dst, int value, size_t n) {
  unsigned char *d = dst;
  for (size_t i = 0; i < n; ++i)
    d[i] = (unsigned char)value;
  return dst;
}

__attribute__((weak)) int memcmp(const void *lhs, const void *rhs, size_t n) {
  const unsigned char *a = lhs, *b = rhs;
  for (size_t i = 0; i < n; ++i)
    if (a[i] != b[i])
      return a[i] - b[i];
  return 0;
}

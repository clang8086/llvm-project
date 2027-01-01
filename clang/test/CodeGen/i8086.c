// REQUIRES: i8086-registered-target
// RUN: %clang -target i8086-unknown-none -ffreestanding -S -emit-llvm %s -o - | FileCheck %s --check-prefix=IR
// RUN: %clang -target i8086-unknown-none -ffreestanding -O0 -c %s -o %t.o
// RUN: %clang -target i8086-unknown-none -ffreestanding -O2 -S %s -o - | FileCheck %s

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#if !defined(__i8086__) || __STDC_HOSTED__
#error expected freestanding I8086
#endif
#if __STDC_VERSION__ >= 201112L
#if __STDC_NO_ATOMICS__ != 1 || __STDC_NO_THREADS__ != 1
#error expected no C atomics or threads
#endif
#endif
_Static_assert(sizeof(int) == 2 && sizeof(void *) == 2, "word size");
_Static_assert(sizeof(long) == 4 && sizeof(long long) == 8, "wide integers");
_Static_assert(sizeof(size_t) == 2 && sizeof(ptrdiff_t) == 2, "offsets");
_Static_assert(_Alignof(uint64_t) == 2 && _Alignof(double) == 2, "alignment");
_Static_assert(sizeof(va_list) == 2, "near va_list");

// IR: target datalayout = "e-m:e-p:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"
struct pair { unsigned x, y; };

// IR: define{{.*}} void @make(ptr{{.*}}sret(%struct.pair)
// CHECK-LABEL: make:
__attribute__((noinline)) struct pair make(unsigned x, unsigned y) {
  return (struct pair){x, y};
}

// IR: define{{.*}} i16 @sum(ptr{{.*}}byval(%struct.pair)
// CHECK-LABEL: sum:
__attribute__((noinline)) unsigned sum(struct pair p, unsigned n, ...) {
  va_list ap;
  va_start(ap, n);
  unsigned total = p.x + p.y;
  for (unsigned i = 0; i < n; ++i)
    total += va_arg(ap, unsigned);
  va_end(ap);
  return total;
}

extern int write_dos(const char *, unsigned);
static const char message[] = "Hello from C!\r\n";
static volatile unsigned counter;

// CHECK-LABEL: main:
// CHECK: call make
// CHECK: call sum
// CHECK: call write_dos
int main(void) {
  struct pair p = make(2, 3);
  counter = sum(p, 2, 4u, 5u);
  if (counter != 14)
    return 1;
  return write_dos(message, sizeof(message) - 1) != sizeof(message) - 1;
}

// Optimizing internal functions can change the IR convention to fastcc.
// CHECK-LABEL: run_fib:
// CHECK: call fib
// CHECK-NEXT: add sp, 2
static unsigned fib(unsigned n) {
  return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

unsigned run_fib(unsigned n) { return fib(n); }

// CHECK-LABEL: interrupt:
// CHECK: int 33
void interrupt(void) { __asm__ volatile("int 0x21"); }

// CHECK-LABEL: add_seven:
// CHECK: add {{[a-z]+}}, 7
unsigned add_seven(unsigned n) {
  __asm__ volatile("add %0, %1" : "+r"(n) : "i"(7) : "cc");
  return n;
}

extern void consume(char *, unsigned);

// IR-LABEL: define{{.*}} void @aligned_buffer(
// IR: alloca [16 x i8], align 16
// CHECK-LABEL: aligned_buffer:
// CHECK: push di
// CHECK-NEXT: and sp, -16
// CHECK: mov di, sp
// CHECK: [bp+4]
// CHECK: lea {{[a-z]+}}, [di{{.*}}]
// CHECK: call consume
// CHECK: mov di, [bp-2]
// CHECK-NEXT: mov sp, bp
void aligned_buffer(unsigned n) {
  _Alignas(16) char buffer[16];
  consume(buffer, n);
}

// CHECK-LABEL: clobber_di:
// CHECK: mov di, sp
// CHECK: push di
// CHECK: mov di, 0
// CHECK: pop di
// CHECK: [di
unsigned clobber_di(void) {
  _Alignas(16) volatile char buffer[16];
  buffer[0] = 45;
  __asm__ volatile("mov di, 0" ::: "di", "memory");
  return buffer[0];
}

struct empty {};

// IR-LABEL: define{{.*}} i16 @after_empty(
// IR: getelementptr inbounds i8, ptr {{.*}}, i16 2
// IR: getelementptr inbounds i8, ptr {{.*}}, i16 2
unsigned after_empty(unsigned n, ...) {
  va_list ap;
  va_start(ap, n);
  (void)va_arg(ap, struct empty);
  unsigned v = va_arg(ap, unsigned);
  va_end(ap);
  return v;
}

// CHECK-LABEL: clobber_bases:
// CHECK: push bp
// CHECK: push di
// CHECK: je [[RESTORE:.LBB[0-9_]+]]
// CHECK: pop di
// CHECK-NEXT: pop bp
// CHECK: [[RESTORE]]:
// CHECK: pop di
// CHECK-NEXT: pop bp
unsigned clobber_bases(unsigned n) {
  _Alignas(16) volatile char x[16];
  x[0] = 42;
  __asm__ goto("mov bp, 0\nmov di, 0\ntest %0, %0\njz %l[zero]"
               :: "r"(n) : "bp", "di", "cc", "memory" : zero);
  return x[0] + 1;
zero:
  return x[0];
}

// CHECK-LABEL: clobber_bp:
// CHECK: push bp
// CHECK: mov bp, 0
// CHECK: pop bp
// CHECK: [bp+
unsigned clobber_bp(unsigned n) {
  __asm__ volatile("mov bp, 0" ::: "bp", "memory");
  return n;
}

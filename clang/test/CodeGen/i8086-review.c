// REQUIRES: i8086-registered-target
// RUN: %clang -target i8086-unknown-none -ffreestanding -O2 -mllvm -verify-machineinstrs -S %s -o - | FileCheck %s
// RUN: %clang -target i8086-unknown-none -ffreestanding -O1 -mllvm -verify-machineinstrs -c %s -o %t.o
// RUN: %clang -target i8086-unknown-none -ffreestanding -emit-llvm -S %s -o - | FileCheck %s --check-prefix=IR

// CHECK-LABEL: byte_remainders:
// CHECK: div
// CHECK: div
unsigned byte_remainders(unsigned char a, unsigned char b) {
  return (unsigned char)(b % a) + (unsigned char)(a % b);
}

// CHECK-LABEL: carry:
// CHECK: add
// CHECK: ;APP
// CHECK: ;NO_APP
// CHECK: add
// CHECK: adc
unsigned long carry(unsigned a, unsigned b) {
  unsigned p, q;
  __asm__ volatile("mov %0, 9\nmov %1, 5\ncmp %2, %2"
                   : "=&r"(p), "=&r"(q) : "r"(a + b) : "cc");
  unsigned long x = ((unsigned long)p << 16) | a;
  unsigned long y = ((unsigned long)q << 16) | b;
  return (y + x) ^ (x & y);
}

struct triple { int a, b, c; };
volatile struct triple source;
void copy(volatile struct triple *p) { *p = source; }

struct aligned { _Alignas(4) int x; int y; };
extern void use(struct aligned *);
// IR-LABEL: define{{.*}} void @byval(
// IR-SAME: byval(%struct.aligned) align 2
// IR: alloca %struct.aligned, align 4
void byval(struct aligned a) { use(&a); }

// IR-LABEL: define{{.*}} ptr @addresses(
// IR: call ptr @llvm.returnaddress.p0(i32 0)
// IR: call void @llvm.prefetch.p0(ptr {{.*}}, i32 1, i32 2, i32 1)
// IR: call ptr @llvm.frameaddress.p0(i32 0)
void *addresses(void) {
  __builtin_prefetch(__builtin_return_address(0), 1, 2);
  return __builtin_frame_address(0);
}

// CHECK-LABEL: memory_operand:
// CHECK: inc word [{{bx|si|di}}]
int memory_operand(int x) {
  __asm__ volatile("inc word %0" : "+m"(x));
  return x;
}

extern long combine(long, unsigned long);
long select_in_call(int a, int b, long c) {
  return combine(a < b ? c : -c, (unsigned long)(a > b ? a : b) /
                                      (c > 2 ? c : 7));
}

// CHECK-LABEL: large_asm:
// CHECK: jmp near
// CHECK: .fill
void large_asm(int n) {
  if (n)
    __asm__ volatile(".fill 200,1,0x90");
}

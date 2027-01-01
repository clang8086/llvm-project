// REQUIRES: i8086-registered-target
// RUN: %clang -target i8086-unknown-none -ffreestanding -O2 -mllvm -verify-machineinstrs -S %s -o - 2>&1 | FileCheck %s --implicit-check-not=warning:
// RUN: %clang -target i8086-unknown-none -ffreestanding -O1 -mllvm -verify-machineinstrs -c %s -o %t.o
// RUN: %clang -target i8086-unknown-none -ffreestanding -Os -mllvm -verify-machineinstrs -c %s -o %t.o

unsigned char lo;

// CHECK-LABEL: byte_use:
// CHECK: mov dx, {{si|di}}
int byte_use(unsigned x) {
  lo = x;
  __asm__ volatile("mov ax, 1\nmov bx, 2\nmov cx, 3\nmov dx, %0"
                   : : "r"(x) : "ax", "bx", "cx", "dx");
  return x;
}

// CHECK-LABEL: constant_in_memory:
// CHECK: mov [[ADDR:bx|si|di]], .LCPI
// CHECK: add {{[a-d]x|si|di}}, [[[ADDR]]]
int constant_in_memory(int x) {
  __asm__("add %0, %1" : "+r"(x) : "rm"(5));
  return x;
}

// CHECK-LABEL: locals:
// CHECK: add {{.*}}, [di+
// CHECK: add {{.*}}, [di+
// CHECK: add {{.*}}, [di+
// CHECK: add {{.*}}, [di+
int locals(int x) {
  _Alignas(16) int a = 1;
  int b = 2, c = 3, d = 4;
  __asm__("add %0, %1\nadd %0, %2\nadd %0, %3\nadd %0, %4"
          : "+r"(x) : "o"(a), "m"(b), "m"(c), "m"(d));
  return x;
}

// CHECK-LABEL: clobber_base:
// CHECK: lea [[PTR:bx|si|di]], [bp+4]
// CHECK: mov bp, 0
// CHECK: inc word [[[PTR]]]
int clobber_base(int x) {
  __asm__ volatile("mov bp, 0\ninc word %0" : "+m"(x) : : "bp");
  return x;
}

// CHECK-LABEL: comment:
int comment(void) {
  int x;
  __asm__("mov %0, 0 ; clear the result" : "=r"(x));
  __asm__ volatile(".ascii \"; int 21h\"");
  return x;
}

// CHECK-LABEL: directive:
// CHECK: jmp near
void directive(int n) {
  if (n)
    __asm__ volatile(".skip 200");
}

// RUN: %clang -target i8086-unknown-none -ffreestanding -O2 -fomit-frame-pointer -S %s -o - | FileCheck %s --check-prefix=LEAF
// LEAF-LABEL: frameless:
// LEAF: push bp
// LEAF: mov bp, 1
// LEAF: pop bp
// LEAF-NEXT: ret
void frameless(void) { __asm__ volatile("mov bp, 1" ::: "bp"); }

// CHECK-LABEL: all_address_regs:
// CHECK: inc word [bp+
int all_address_regs(int x) {
  __asm__ volatile("inc word %0 ; in the end" : "+m"(x) : : "bx", "si", "di");
  return x;
}

// RUN: not %clang -target i8086-unknown-none -ffreestanding -O2 -DBAD_BASES -S %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=BAD
#ifdef BAD_BASES
// BAD: write to reserved register 'BP'
// BAD: write to reserved register 'DI'
int bound_bp(int n) {
  register int x __asm__("bp") = n;
  __asm__ volatile("test %0, %0" : : "r"(x));
  return x;
}

int bound_di(int n) {
  _Alignas(16) volatile int local = n;
  register int x __asm__("di");
  __asm__ volatile("mov %0, 7" : "=r"(x));
  return local + x;
}
#endif

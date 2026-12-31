# RUN: llvm-mc -triple=i8086 -disassemble %s 2>&1 | FileCheck %s

# POP CS, PUSHA, POPA, undocumented group 1 alias, MOV CS,AX.
0x0f 0x60 0x61 0x82 0x8e 0xc8 0xd6
# CHECK-COUNT-6: warning: invalid instruction encoding
# CHECK: salc

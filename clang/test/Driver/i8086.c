// RUN: %clang -target i8086-unknown-none -ffreestanding -nostdlib -### %s -o test.com 2>&1 | FileCheck %s
// CHECK: "-cc1" "-triple" "i8086-unknown-none"
// CHECK-SAME: "-emit-obj"
// CHECK-SAME: "-ffreestanding"
// CHECK: "{{.*}}ld.lld{{.*}}" "-Bstatic" "-m" "elf_i8086"
// CHECK-NOT: crt0
// CHECK-NOT: "-lc"
// CHECK: "-o" "test.com"

// RUN: not %clang -target i8086-unknown-none -fPIC -c -### %s 2>&1 | FileCheck %s --check-prefix=PIC
// RUN: not %clang -target i8086-unknown-none -fstack-protector -c -### %s 2>&1 | FileCheck %s --check-prefix=SSP
// PIC: unsupported option '-fPIC' for target 'i8086-unknown-none'
// SSP: unsupported option '-fstack-protector' for target 'i8086-unknown-none'
// RUN: %clang -target i8086-unknown-none -ffreestanding -nostdlib -### %s -o test.com 2>&1 | FileCheck %s
// RUN: %clang -target i8086-unknown-none -ffreestanding -### %s -o test.com 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: %clang -target i8086-unknown-none -nodefaultlibs -### %s -o test.com 2>&1 | FileCheck %s --check-prefix=NO-RT
// RUN: %clang -target i8086-unknown-none -r -### %s -o test.o 2>&1 | FileCheck %s --check-prefix=NO-RT
// RUN: mkdir -p %t/lib/i8086-unknown-none
// RUN: touch %t/lib/i8086-unknown-none/libclang_rt.builtins.a
// RUN: %clang -target i8086 -resource-dir %t -print-libgcc-file-name | FileCheck %s --check-prefix=SHORT
// SHORT: lib{{[/\\]}}i8086-unknown-none{{[/\\]}}libclang_rt.builtins.a
// CHECK: "-cc1" "-triple" "i8086-unknown-none"
// CHECK-SAME: "-emit-obj"
// CHECK-SAME: "-ffreestanding"
// CHECK: "{{.*}}ld.lld{{.*}}" "-Bstatic" "-m" "elf_i8086"
// CHECK-NOT: crt0
// CHECK-NOT: "-lc"
// CHECK-NOT: libclang_rt
// CHECK: "-o" "test.com"

// DEFAULT: "{{.*}}ld.lld{{.*}}" "-Bstatic" "-m" "elf_i8086"
// DEFAULT-NOT: crt0
// DEFAULT-NOT: "-lc"
// DEFAULT-SAME: "{{[^"]*}}libclang_rt.builtins{{[^"]*}}.a"
// DEFAULT-NOT: "-lc"
// DEFAULT-SAME: "-o" "test.com"

// NO-RT: "{{.*}}ld.lld{{.*}}" "-Bstatic" "-m" "elf_i8086"
// NO-RT-NOT: crt0
// NO-RT-NOT: libclang_rt
// NO-RT-NOT: "-lc"
// NO-RT: "-o"

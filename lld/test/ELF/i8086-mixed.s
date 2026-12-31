; REQUIRES: i8086
; RUN: split-file %s %t
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/main.s -o %t/main.o
; RUN: yaml2obj %t/say.yaml -o %t/say.o
; RUN: ld.lld %t/say.o %t/main.o -o %t/short.com
; RUN: %python -c "assert open(r'%t/short.com','rb').read() == bytes.fromhex('eb0a0000 ba1401b409cd21c3 e8f5ffb8004ccd21 486924')"
; RUN: ld.lld %t/main.o %t/say.o -o %t/first.com
; RUN: %python -c "assert open(r'%t/first.com','rb').read() == bytes.fromhex('e80500b8004ccd21 ba1001b409cd21c3 486924')"
; RUN: ld.lld -m elf_i8086 -e say --defsym=message=0x456 %t/say.o -o %t/nasm.com
; RUN: %python -c "assert open(r'%t/nasm.com','rb').read() == bytes.fromhex('ba5604b409cd21c3')"

; RUN: ld.lld -r %t/main.o %t/say.o -o %t/partial.o
; RUN: ld.lld %t/partial.o -o %t/relinked.com
; RUN: cmp %t/first.com %t/relinked.com

;--- main.s
.globl _start, message
_start:
  call say
  mov ax, 4c00h
  int 21h

.data
message: .ascii "Hi$"

;--- say.yaml
# NASM -f elf32, BITS 16, section .text align=1
# say: mov dx, message / mov ah, 9 / int 21h / ret
--- !ELF
FileHeader:
  Class: ELFCLASS32
  Data: ELFDATA2LSB
  Type: ET_REL
  Machine: EM_386
Sections:
  - Name: .text
    Type: SHT_PROGBITS
    Flags: [SHF_ALLOC, SHF_EXECINSTR]
    AddressAlign: 1
    Content: BA0000B409CD21C3
  - Name: .rel.text
    Type: SHT_REL
    Info: .text
    Relocations:
      - Offset: 1
        Symbol: message
        Type: R_386_16
Symbols:
  - Name: say
    Binding: STB_GLOBAL
    Section: .text
  - Name: message
    Binding: STB_GLOBAL

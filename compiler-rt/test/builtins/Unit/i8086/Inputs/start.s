// Pass the C test result to DOS.
.globl _start
_start:
  call main
  mov ah, 4ch
  int 21h

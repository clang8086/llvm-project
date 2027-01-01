.globl _start, write_dos
_start:
  call main
  mov ah, 4ch
  int 21h

; int write_dos(const char *data, size_t count)
write_dos:
  push bp
  mov bp, sp
  mov dx, [bp+4]
  mov cx, [bp+6]
  mov bx, 1
  mov ah, 40h
  int 21h
  jnc done
  mov ax, -1
done:
  pop bp
  ret

; Test-only INT 33h: expose a pointer position without a physical mouse.
bits 16
cpu 8086
org 0x100
    mov dx, handler
    mov ax, 0x2533
    int 0x21
    mov dx, (resident_end - $$ + 0x10f) / 16
    mov ax, 0x3100
    int 0x21

handler:
    cmp ax, 0
    je .reset
    cmp ax, 3
    je .get
    cmp ax, 4
    je .set
    xor ax, ax
    iret
.reset:
    mov ax, 0xffff
    mov bx, 2
    iret
.get:
    xor bx, bx
    mov cx, [cs:x]
    mov dx, [cs:y]
    iret
.set:
    mov [cs:x], cx
    mov [cs:y], dx
    iret
x   dw 0
y   dw 0
resident_end:

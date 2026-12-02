; DOS test: occupy the upper 16 KiB before Petite attempts native Tandy.
cpu 8086
bits 16
org 100h
    cli
    mov sp, stack_top
    sti
    mov bx, (stack_top - $$ + 100h + 15) / 16
    mov ah, 4ah
    int 21h
    jc fail
    mov ax, 5800h
    int 21h
    jc fail
    push ax
    mov ax, 5801h
    mov bx, 2
    int 21h
    jc fail
    mov ah, 48h
    mov bx, 400h
    int 21h
    jc fail
    mov si, ax
    pop bx
    mov ax, 5801h
    int 21h
    jc fail
    cmp si, 9800h
    jne fail
    mov dx, (stack_top - $$ + 100h + 15) / 16
    mov ax, 3100h
    int 21h
fail:
    mov ax, 4c01h
    int 21h
times 128 db 0
stack_top:

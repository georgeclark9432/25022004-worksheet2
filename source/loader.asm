global loader

extern sum_of_three
extern factorial
extern fibonacci
extern kmain

MAGIC_NUMBER      equ 0x1BADB002
FLAGS             equ 0x0
CHECKSUM          equ -MAGIC_NUMBER
KERNEL_STACK_SIZE equ 4096

section .bss
align 4
kernel_stack:
    resb KERNEL_STACK_SIZE

section .text
align 4
    dd MAGIC_NUMBER
    dd FLAGS
    dd CHECKSUM

loader:
    mov eax, 0xCAFEBABE
    mov esp, kernel_stack + KERNEL_STACK_SIZE

    push dword 3
    push dword 2
    push dword 1
    call sum_of_three
    add esp, 12
    mov ebx, eax

    push dword 5
    call factorial
    add esp, 4
    mov esi, eax

    push dword 10
    call fibonacci
    add esp, 4
    mov edi, eax

    call kmain

.loop:
    jmp .loop

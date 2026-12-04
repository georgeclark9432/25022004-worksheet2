global outb
global outw
global inb

outb:
    mov al, [esp + 8]
    mov dx, [esp + 4]
    out dx, al
    ret

outw:
    mov ax, [esp + 8]
    mov dx, [esp + 4]
    out dx, ax
    ret

inb:
    mov dx, [esp + 4]
    in al, dx
    ret

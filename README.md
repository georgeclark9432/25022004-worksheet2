# Worksheet 2 – Tiny OS

UFCFWK-15-2 Operating Systems

A tiny operating system for 32-bit x86. GRUB boots it from an ISO image, and it runs in qemu. This README covers Part 1 (booting, calling C and a framebuffer driver).

## Repository layout

```
Makefile
README.md
.gitignore
source/
    loader.asm        multiboot header, kernel stack, calls into C
    link.ld           linker script: places the kernel at 1 MB
    kmain.c           the test kernel
    maths.c / .h      C functions called from the loader (Task 2)
drivers/
    io.s / io.h       outb: writes a byte to an I/O port
    frame_buffer.c/.h framebuffer driver and its 2D API (Task 3)
iso/
    boot/grub/
        menu.lst          GRUB configuration
        stage2_eltorito   GRUB Legacy boot loader (copied from /opt/os)
```

## Building and running

| Command | What it does |
|---|---|
| `make` | Builds `kernel.elf`, copies it to `iso/boot/` and creates `os.iso` |
| `make run` | Boots the ISO, shows the OS screen in the terminal (curses mode) and logs the kernel's CPU state to `logQ.txt` |
| `make stop` | Stops qemu. Run it from a second terminal. |
| `make clean` | Removes everything that was built |

- **Quitting:** press **Alt+2** to switch to qemu's monitor, type `quit` and press Enter (Alt+1 goes back to the OS screen). Or open a second terminal and run `make stop`.
- **Terminal size:** the screen is 80 columns × 25 rows, so the terminal must be at least that big. `make run` checks this and stops with a message if it is too small. In VS Code, drag the terminal panel taller or maximise it.
- **Logging:** `make run QEMU_LOG=` turns the log off.

### Why not `-nographic`?

The worksheet's `run` target uses `qemu-system-i386 -nographic`. With `-nographic` qemu shows no screen at all. The terminal only shows text that the BIOS and GRUB print through BIOS calls, which the BIOS copies to the serial console. Our kernel writes straight to video memory at 0xB8000, so with `-nographic` you see GRUB's menu, then `Booting 'os'` and the Multiboot line, then nothing. `-display curses` draws the real VGA text screen in the terminal instead.

The run command doesn't use `-serial mon:stdio` either. That option and the curses screen both read the keyboard, and whichever reads first gets each key. So some keys never reach the OS, and the Ctrl-A X quit keys stop working once about 32 keys have gone to the serial port.

---

## Task 1 – Booting with GRUB

### The multiboot header

GRUB only jumps to a kernel if it finds a *multiboot header* near the start of the file. The header is three 4-byte values at the start of `.text`:

```nasm
MAGIC_NUMBER      equ 0x1BADB002
FLAGS             equ 0x0
CHECKSUM          equ -MAGIC_NUMBER

section .text
align 4
    dd MAGIC_NUMBER
    dd FLAGS
    dd CHECKSUM
```

The rule is that `MAGIC_NUMBER + FLAGS + CHECKSUM` must equal 0, so with no flags the checksum is just `-MAGIC_NUMBER`. In 32-bit arithmetic, 0x1BADB002 + 0xE4524FFE = 0x100000000, which wraps round to 0.

The section is written `section .text` with **no colon**. The worksheet shows `section .text:`, but NASM then names the section `.text:`, colon included. The linker script's `*(.text)` doesn't match that name, so the header might not end up at the start of the kernel. This was checked with `objdump -h`.

The first thing the kernel does is load a value we can look for in the log:

```nasm
loader:
    mov eax, 0xCAFEBABE
```

### The linker script

`source/link.ld` tells `ld` how to lay the kernel out in memory:

```
ENTRY(loader)

SECTIONS {
    . = 0x00100000;

    .text ALIGN (0x1000) :
    {
        *(.text)
    }
    ...
```

- `ENTRY(loader)`: execution starts at the `loader` label.
- `. = 0x00100000`: the kernel is loaded at 1 MB. Memory below 1 MB is used by the BIOS, GRUB and memory-mapped hardware such as the framebuffer at 0xB8000.
- Each section (`.text`, `.rodata`, `.data`, `.bss`) starts on a 4 KB boundary.

`loader.o` is the first object file on the `ld` command line. So the multiboot header is the very first thing in `.text`, well within the first 8 KB of the file where GRUB looks for it.

### GRUB and the ISO

GRUB Legacy needs its `stage2_eltorito` file and a `menu.lst` that says where the kernel is:

```
default=0
timeout=0

title os
kernel /boot/kernel.elf
```

`genisoimage` then builds a bootable CD image. `-b boot/grub/stage2_eltorito` makes GRUB the boot program, and `-no-emul-boot -boot-load-size 4 -boot-info-table` are the El Torito settings GRUB Legacy needs.

The Makefile does every step:

```make
kernel.elf: $(OBJECTS) source/link.ld
	ld $(LDFLAGS) $(OBJECTS) -o kernel.elf

os.iso: kernel.elf iso/boot/grub/menu.lst iso/boot/grub/stage2_eltorito
	cp kernel.elf iso/boot/kernel.elf
	genisoimage -R -b boot/grub/stage2_eltorito ... -o os.iso iso
```

### Proof that it booted

`make run` logs the CPU registers to `logQ.txt` each time qemu runs a new block of code (`-d cpu -D logQ.txt`). `-dfilter 0x100000..0x1fffff` limits the log to code between 1 MB and 2 MB, which is our kernel. Logging the BIOS and GRUB as well made a 200 MB log and slowed the boot to about 30 seconds.

The first entry in the log is the moment GRUB jumps to `loader`. EAX holds 0x2BADB002, the value a multiboot boot loader leaves in EAX so the kernel knows how it was booted:

```
$ grep -m1 "^EAX=" logQ.txt
EAX=2badb002 EBX=0002cd80 ECX=00000001 EDX=00000000
```

The next entry is after `mov eax, 0xCAFEBABE` has run:

```
$ grep -m1 -A2 "EAX=cafebabe" logQ.txt
EAX=cafebabe EBX=0002cd80 ECX=00000001 EDX=00000000
ESI=0002cef0 EDI=0002cef1 EBP=00067ee0 ESP=00103ff0
EIP=00100327 EFL=00000046 [---Z-P-] CPL=0 II=0 A20=1 SMM=0 HLT=0
```

EIP is just above 0x00100000, so the CPU is running our kernel at 1 MB.

![EAX = 0xCAFEBABE in logQ.txt](screenshots/task1_log.png)

---

## Task 2 – Calling C from assembly

### A stack for C

C code needs a stack for return addresses, arguments and local variables, but nothing has set one up yet. The loader reserves 4 KB in `.bss` and points ESP at the **top** of it, because the x86 stack grows downwards:

```nasm
KERNEL_STACK_SIZE equ 4096

section .bss
align 4
kernel_stack:
    resb KERNEL_STACK_SIZE
...
    mov esp, kernel_stack + KERNEL_STACK_SIZE
```

### The cdecl calling convention

gcc uses the *cdecl* convention, so the assembly has to follow the same rules:

1. Arguments are pushed on the stack **right to left**, so the first argument ends up nearest the top.
2. `call` pushes the return address and jumps to the function.
3. The result comes back in **EAX**.
4. The caller removes the arguments afterwards (`add esp, 4 × number of arguments`).
5. EBX, ESI, EDI and EBP are *callee-saved*: a C function must give them back unchanged.

```nasm
    push dword 3
    push dword 2
    push dword 1
    call sum_of_three
    add esp, 12
    mov ebx, eax
```

This is `sum_of_three(1, 2, 3)`. After the call EAX is 6. It is copied into EBX, which C functions are not allowed to change, so the value survives the later calls.

### The C functions

`source/maths.c` has `sum_of_three` from the book, plus two functions of my own:

```c
int factorial(int n) {
    int result = 1;
    for (int i = 2; i <= n; i++)
        result *= i;
    return result;
}

int fibonacci(int n) {
    int a = 0;
    int b = 1;
    for (int i = 0; i < n; i++) {
        int next = a + b;
        a = b;
        b = next;
    }
    return a;
}
```

The loader calls `factorial(5)` and `fibonacci(10)` and keeps the results in ESI and EDI. Then it calls `kmain`, the C entry point of the kernel.

### Compiling C for a kernel

There is no operating system underneath the kernel, so gcc is told not to rely on one:

| Flag | Why |
|---|---|
| `-m32` | Produce 32-bit code |
| `-nostdlib -nodefaultlibs -nostartfiles` | Don't link the C library or its start-up code; they need an OS |
| `-nostdinc` | Don't use the system headers (no `stdio.h` here) |
| `-fno-builtin` | Don't swap our code for built-in library functions |
| `-fno-stack-protector` | Stack protection needs support code we don't have |
| `-fno-pie` | Use fixed addresses, since the kernel is always loaded at 1 MB |
| `-Wall -Wextra -Werror` | Every warning is treated as an error |

### Proof

When the kernel reaches its final `jmp .loop`, the log shows the three results still in the callee-saved registers:

```
EAX=00000000 EBX=00000006 ECX=00000020 EDX=000003d5
ESI=00000078 EDI=00000037 EBP=00067ee0 ESP=00104000
```

EBX = 6 = `sum_of_three(1, 2, 3)`, ESI = 0x78 = 120 = `factorial(5)` and EDI = 0x37 = 55 = `fibonacci(10)`. ESP is back at 0x104000, the top of the kernel stack, so every push was matched by a pop.

![C function results in the registers](screenshots/task2_log.png)

---

## Task 3 – Framebuffer driver

### Memory-mapped I/O: writing characters

In text mode the screen is 80 × 25 *cells* of memory starting at address 0xB8000. Writing to that memory changes the screen straight away. Each cell is 16 bits:

| Bits 15–12 | Bits 11–8 | Bits 7–0 |
|---|---|---|
| background colour | foreground colour | ASCII character |

```c
static volatile unsigned short *const fb = (volatile unsigned short *) FB_ADDRESS;

static unsigned short make_cell(char c, unsigned char attribute) {
    return (unsigned short) (attribute << 8) | (unsigned char) c;
}
```

x86 is little-endian, so the character byte (the low byte) is stored first in memory and the colour byte second. That matches the book's description of 0x41 ('A') followed by 0x0F (white on black). The pointer is `volatile` so the compiler always does the write: it is talking to hardware, not ordinary memory.

The cell at column x, row y is at index `y * 80 + x`.

### I/O ports: moving the cursor

The blinking cursor is not in memory. It is controlled through two I/O ports, which need the `out` instruction. C can't produce that instruction itself, so `drivers/io.s` wraps it in a function:

```nasm
outb:
    mov al, [esp + 8]
    mov dx, [esp + 4]
    out dx, al
    ret
```

With cdecl, `[esp + 4]` is the first argument (the port) and `[esp + 8]` the second (the byte to send). The cursor position is a 16-bit number, but the port takes one byte at a time, so it is sent in two halves:

```c
void fb_move_cursor(unsigned short pos) {
    outb(FB_COMMAND_PORT, FB_HIGH_BYTE_COMMAND);
    outb(FB_DATA_PORT, (pos >> 8) & 0x00FF);
    outb(FB_COMMAND_PORT, FB_LOW_BYTE_COMMAND);
    outb(FB_DATA_PORT, pos & 0x00FF);
}
```

Port 0x3D4 says *which* byte is coming (14 = high byte, 15 = low byte), and port 0x3D5 carries the byte itself.

### The 2D API

The driver remembers a cursor position (x, y) and the current colour, so callers don't have to work out cell indexes:

| Function | Purpose |
|---|---|
| `fb_clear()` | Fill the screen with spaces in the current colour and move to (0, 0) |
| `fb_set_colour(fg, bg)` | Set the colour for the following text (16 colours, `FB_BLACK` … `FB_WHITE`) |
| `fb_move(x, y)` | Move the cursor, keeping it on screen |
| `fb_write_char(c)` | Write one character and move the cursor on. `\n` starts a new line. |
| `fb_write_string(s)` | Write a null-terminated string |
| `fb_write(buf, len)` | Write `len` characters (the book's `write`) |
| `fb_write_int(n)` | Write a signed decimal number |
| `fb_write_hex(n)` | Write a number as `0x` and eight hex digits |
| `fb_newline()` | Go to the start of the next line |
| `fb_write_cell(i, c, fg, bg)` / `fb_move_cursor(pos)` | The book's low-level functions |

At the end of a line, writing wraps to the next one. At the bottom of the screen everything scrolls up a line:

```c
static void scroll(void) {
    for (unsigned int i = 0; i < FB_WIDTH * (FB_HEIGHT - 1); i++)
        fb[i] = fb[i + FB_WIDTH];
    for (unsigned int i = FB_WIDTH * (FB_HEIGHT - 1); i < FB_WIDTH * FB_HEIGHT; i++)
        fb[i] = make_cell(' ', colour);
}
```

`fb_write_int` builds the digits backwards into a small array, then prints them in reverse. Before negating a negative number it converts it to `unsigned int`, because negating the most negative `int` would overflow.

### The test kernel

`kmain` uses every part of the API:
- a title bar drawn with `fb_write_cell`
- the Task 2 results
- a negative number and a hex number
- all 16 colours
- text placed with `fb_move`, including on the bottom row
- the hardware cursor left at the end of the last line

![Tiny OS framebuffer test in qemu](screenshots/task3_screen.png)

![make building the kernel and ISO](screenshots/make.png)

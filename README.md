# Worksheet 2 – Tiny OS

UFCFWK-15-2 Operating Systems

A tiny operating system for 32-bit x86. GRUB boots it from an ISO image, and it runs in qemu.

- **Part 1:** booting, calling C from assembly, and a framebuffer driver.
- **Part 2:** keyboard interrupts, an input buffer with `getc`/`readline`, and a terminal.

## Repository layout

```
Makefile
README.md
.gitignore
source/
    loader.asm        multiboot header, kernel stack, calls into C
    link.ld           linker script: places the kernel at 1 MB
    kmain.c           sets up the screen and interrupts, then starts the terminal
    maths.c / .h      C functions called from the loader (Part 1, Task 2)
    terminal.c / .h   the myos> terminal and its commands (Part 2, Task 3)
drivers/
    io.s / io.h       outb, outw and inb: I/O port access
    type.h            fixed-size integer types (u8int, u32int, ...)
    frame_buffer.c/.h framebuffer driver and its 2D API (Part 1, Task 3)
    pic.c / .h        remaps and acknowledges the Programmable Interrupt Controller
    interrupts.c / .h the IDT and the C interrupt handler
    interrupt_handlers.s          load_idt (the lidt instruction)
    interrupt_asm.s               interrupt entry points that save registers and call C
    hardware_interrupt_enabler.s/.h  sti, cli, wait_for_interrupt, halt_cpu
    keyboard.c / .h   reads scan codes and turns them into ASCII
    input.c / .h      the input buffer, getc and readline (Part 2, Task 2)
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

- **Quitting:** type `shutdown` at the `myos>` prompt. You can also press **Alt+2** to switch to qemu's monitor, type `quit` and press Enter (Alt+1 goes back to the OS screen), or run `make stop` from a second terminal.
- **Terminal size:** the screen is 80 columns × 25 rows, so the terminal must be at least that big. `make run` checks this and stops with a message if it is too small. In VS Code, drag the terminal panel taller or maximise it.
- **Logging:** `-d cpu,int -D logQ.txt` logs the CPU state for each block of kernel code and every interrupt. `make run QEMU_LOG=` turns the log off.
- **`-no-reboot`:** if the kernel crashes badly (a triple fault), qemu stops instead of rebooting over and over.

### Why not `-nographic`?

The worksheet's `run` target uses `qemu-system-i386 -nographic`. With `-nographic` qemu shows no screen at all. The terminal only shows text that the BIOS and GRUB print through BIOS calls, which the BIOS copies to the serial console. Our kernel writes straight to video memory at 0xB8000, so with `-nographic` you see GRUB's menu, then `Booting 'os'` and the Multiboot line, then nothing. `-display curses` draws the real VGA text screen in the terminal instead.

The run command doesn't use `-serial mon:stdio` either. That option and the curses screen both read the keyboard, and whichever reads first gets each key. So some keys never reach the OS, and the Ctrl-A X quit keys stop working once about 32 keys have gone to the serial port.

---

# Part 1 – Booting, C and the framebuffer

This part describes the code at the end of Part 1 (the commit "Document Part 1 with screenshots"). In Part 2, `kmain` runs the terminal instead of the test screen, and it never returns. So the test screen and the register values at the final `jmp .loop` only appear when that commit is built.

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

---

# Part 2 – Inputs and interrupts

## How a key press reaches the terminal

```
key pressed
 → the keyboard controller puts a scan code in port 0x60 and raises IRQ 1
 → the master PIC turns IRQ 1 into interrupt 33 (0x20 + 1)
 → the CPU looks up entry 33 in the IDT and jumps to interrupt_handler_33
 → interrupt_asm.s saves the registers and calls interrupt_handler() in C
 → keyboard_interrupt() reads the scan code, turns it into ASCII,
   stores it in the input buffer and shows it on the screen
 → pic_acknowledge() tells the PIC the interrupt has been handled
 → iret returns to the code that was interrupted
```

## Task 1 – Displaying keyboard input

### Reading from I/O ports

`outb` from Part 1 writes to a port; `inb` reads one:

```nasm
inb:
    mov dx, [esp + 4]
    in al, dx
    ret
```

The port number is the first argument. The byte read is left in AL, which is where cdecl expects an 8-bit return value. `outw` writes 16 bits at once; the `shutdown` command needs it.

### Types

The worksheet says to create `types.h`, but its `pic.h`, `interrupts.h` and `keyboard.h` all include `drivers/type.h`, so the file is called `drivers/type.h`. It gives fixed-size names such as `u8int` (8 bits) and `u32int` (32 bits). Exact sizes matter when a struct has to match a layout the hardware expects.

### The PIC

The keyboard doesn't talk to the CPU directly. It raises IRQ 1 on the Programmable Interrupt Controller (PIC), and the PIC interrupts the CPU. There are two PICs: the master handles IRQs 0–7, and the slave handles IRQs 8–15 and is chained to the master's IRQ 2.

When the computer starts, the master PIC sends IRQs 0–7 as interrupts 8–15. But interrupts 0–31 are reserved for CPU exceptions (8 is a double fault), so a key press would look like a CPU error. `pic_remap` reprograms both PICs with four Initialisation Command Words (ICWs):

| Write | Master (0x20/0x21) | Slave (0xA0/0xA1) | Meaning |
|---|---|---|---|
| ICW1 | `0x11` | `0x11` | start initialisation; an ICW4 will follow |
| ICW2 | `0x20` | `0x28` | first interrupt number: IRQs 0–7 become 32–39, IRQs 8–15 become 40–47 |
| ICW3 | `0x04` | `0x02` | the slave is on the master's IRQ 2 (bit 2); the slave's cascade identity is 2 |
| ICW4 | `0x01` | `0x01` | 8086 mode |

Then `pic_remap` writes `0xFF` to both data ports, which *masks* (turns off) every IRQ. `interrupts_install_idt` unmasks only IRQ 1, as in the worksheet:

```c
outb(PIC_1_DATA, inb(PIC_1_DATA) & ~(1 << 1));
```

Every other IRQ stays off because the IDT has no entry for it. If the timer (IRQ 0) were on, its first tick would reach an IDT entry that isn't present. The CPU would raise an exception for that, find no handler for that either, and reset (a *triple fault*).

Before unmasking, `interrupts_install_idt` calls `keyboard_flush`, which reads and throws away any bytes already waiting in the keyboard controller:

```c
void keyboard_flush(void)
{
    while (inb(KEYBOARD_STATUS_PORT) & KEYBOARD_OUTPUT_FULL)
        keyboard_read_scan_code();
}
```

Without this, a key pressed while the kernel is starting leaves its byte unread in the controller. Reprogramming the PIC wipes the interrupt that byte raised, and the controller doesn't raise IRQ 1 again until the byte is read. Nothing ever reads it, so the keyboard stays dead for the whole session.

When a handler finishes it must send an End Of Interrupt (`0x20`), or the PIC won't deliver that IRQ again:

```c
void pic_acknowledge(u32int interrupt)
{
    if (interrupt < PIC_1_OFFSET || interrupt > PIC_2_END)
        return;

    if (interrupt >= PIC_2_OFFSET)
        outb(PIC_2_COMMAND_PORT, PIC_ACKNOWLEDGE);
    outb(PIC_1_COMMAND_PORT, PIC_ACKNOWLEDGE);
}
```

An interrupt from the slave also passes through the master, so it needs acknowledging on both.

### The Interrupt Descriptor Table

The IDT has 256 entries of 8 bytes, one per interrupt number. Each entry says where the handler is and what kind of gate it is:

| Field | Value | Meaning |
|---|---|---|
| `offset_low` / `offset_high` | address of `interrupt_handler_33` | the handler's address, split into two 16-bit halves |
| `segment_selector` | `0x08` | the code segment GRUB set up (the log shows `CS=0008`) |
| `type_and_attr` | `0x8E` | present (bit 7), privilege level 0 (bits 6–5), S = 0, 32-bit interrupt gate (`1110`) |

The structs are `__attribute__((packed))`, so gcc adds no padding and the bytes line up with what the CPU reads. `lidt` loads the table's size and address:

```c
idt.address = (u32int) &idt_descriptors;
idt.size = sizeof(struct IDTDescriptor) * INTERRUPTS_DESCRIPTOR_COUNT - 1;
load_idt((u32int) &idt);
```

The size field holds the offset of the *last valid byte*, so it is 256 × 8 − 1 = 2047 (0x7FF). The worksheet leaves out the `- 1`.

Because this is an *interrupt* gate, the CPU turns interrupts off (clears IF) while the handler runs, and `iret` turns them back on. So a second key press can't interrupt the handler halfway through.

### The assembly entry points

The CPU jumps to `interrupt_handler_33` having pushed only EFLAGS, CS and EIP. The macros in `interrupt_asm.s` make every handler push the same things, then jump to one common handler:

- `no_error_code_interrupt_handler 33` pushes a dummy error code of 0, then the interrupt number.
- `error_code_interrupt_handler 14` pushes only the number. For exceptions like 14 (page fault), the CPU has already pushed a real error code. Handler 14 is there for later chapters; it isn't in the IDT yet.

`common_interrupt_handler` pushes the general registers and calls `interrupt_handler` in C. Afterwards it pops them again, removes the interrupt number and error code with `add esp, 8`, and returns with `iret`. Just before the `call`, the stack looks like this (lowest address first), and C receives it as three arguments:

```
edi esi ebp edx ecx ebx eax | interrupt number | error code eip cs eflags
\_____ struct cpu_state ___/   u32int interrupt   \__ struct stack_state __/
```

The registers were pushed eax first, so eax ends up at the *highest* address. The worksheet's `struct cpu_state` lists eax first, so its `cpu.eax` would really read the saved edi. Here the fields are in the reverse of push order (edi first), so each field names the right register.

### The keyboard driver

The keyboard sends *scan codes*, not ASCII. It sends one byte when a key goes down (the *make* code) and the same byte with bit 7 set when it comes up (the *break* code). `keyboard_read_scan_code` reads a code from port 0x60. `keyboard_scan_code_to_ascii` turns a make code into a character using the worksheet's US layout table.

The handler keeps reading codes while bit 0 of the status port (0x64) says one is waiting:

```c
while (inb(KEYBOARD_STATUS_PORT) & KEYBOARD_OUTPUT_FULL) {
    input = keyboard_read_scan_code();

    if (input == KEYBOARD_EXTENDED_PREFIX) {
        extended_key = 1;
        continue;
    }
    if (extended_key) {
        extended_key = 0;
        continue;
    }
    if ((input & KEYBOARD_RELEASE_BIT) || input > KEYBOARD_MAX_ASCII)
        continue;

    ascii = keyboard_scan_code_to_ascii(input);
    if (ascii == '\b') {
        if (input_remove_last())
            fb_backspace();
    } else if (ascii == '\n') {
        if (input_add('\n'))
            fb_newline();
    } else if (ascii != 0) {
        if (input_add(ascii))
            fb_write_char(ascii);
    }
}
```

- **Extended keys:** the arrow keys send `0xE0` followed by a code that also belongs to a numpad key (up is `0xE0 0x48`, and `0x48` is numpad 8). Without the `extended_key` check, the arrows would type 8, 2, 4 and 6. The driver skips `0xE0` and the byte after it.
- **Backspace:** `fb_backspace` moves the cursor back one cell and blanks it. At the start of a line it moves to the end of the line above, so a long line that wrapped can be deleted back across the wrap.
- **Enter:** moves to a new line.
- **Other characters:** are written at the cursor.

A key is only shown if the input buffer (Task 2) accepts it, so the screen always matches what is stored. That is also what stops backspace deleting the `myos>` prompt: at the start of a line, there is nothing in the buffer to remove.

The table has no Shift handling, so capitals come out in lower case, and symbols such as `!` can't be typed.

**Clearing the screen:** the screen is cleared when the OS starts and by the terminal's `clear` command. When typing reaches the bottom, Part 1's `scroll` moves everything up a line, so nothing on screen is lost.

### Proof

The log records every interrupt (`-d int`). This is the first keyboard interrupt:

```
$ grep -m1 -A3 " v=21 " logQ.txt
     0: v=21 e=0000 i=0 cpl=0 IP=0008:00100d46 pc=00100d46 SP=0010:00104e7c env->regs[R_EAX]=00000000
EAX=00000000 EBX=00000006 ECX=00000020 EDX=00000000
ESI=00000078 EDI=00000037 EBP=00104e98 ESP=00104e7c
EIP=00100d46 EFL=00000246 [---Z-P-] CPL=0 II=0 A20=1 SMM=0 HLT=0
```

- `v=21` is interrupt 0x21 = 33, and `i=0` means it came from hardware, not from an `int` instruction.
- `IP=0008:00100d46` is where the CPU was interrupted. `objdump -d kernel.elf` shows that address is the `cli` straight after `hlt` in `wait_for_interrupt`: the CPU was asleep, waiting for a key.
- EFL `0x246` has bit 9 (IF) set, so interrupts were on.
- Further down the same entry, `IDT= 00105020 000007ff` shows our table's address and its 2047-byte limit.
- EBX, ESI and EDI still hold 6, 120 and 55 from Part 1. They are callee-saved, so nothing has changed them since the loader set them.

![keyboard interrupt 33 in logQ.txt](screenshots/part2_log.png)

## Task 2 – Input buffer: getc and readline

### The circular buffer

`drivers/input.c` keeps typed characters in a 256-byte circular buffer with three indexes:

```
          read_index              line_start      write_index
              v                        v               v
  ... | e c h o   h i \n | h e l | ...
        finished lines,     the line still
        ready for getc      being typed
```

- `write_index`: where the interrupt handler stores the next key.
- `line_start`: where the line being typed begins. Everything before it is a finished line, ended with Enter.
- `read_index`: the next character `getc` will return.

Every index wraps round with `% INPUT_BUFFER_SIZE`, so the same 256 bytes are reused forever and nothing is ever copied or shifted.

The interrupt handler calls two functions:

- `input_add(c)` stores a key. If the key is `'\n'`, it also moves `line_start` up to `write_index`, which *finishes* the line.
- `input_remove_last()` handles backspace. It only removes a character if `write_index != line_start`, so it can never touch a finished line.

### getc

```c
char getc(void)
{
    char c;

    disable_hardware_interrupts();
    while (read_index == line_start)
        wait_for_interrupt();

    c = buffer[read_index];
    read_index = next(read_index);
    enable_hardware_interrupts();
    return c;
}
```

- **Only finished lines:** `getc` stops at `line_start`, not `write_index`, so it only returns characters from lines that have been ended with Enter. A Unix terminal works the same way in its normal (*canonical*) mode. This is what lets backspace edit a line before anything reads it.
- **Empty buffer:** `getc` waits rather than returning a made-up value. `wait_for_interrupt` is `sti; hlt; cli`, which stops the CPU until the next interrupt. While the terminal waited 3 seconds for a key, qemu used 0 CPU ticks.
- **Why `sti` and `hlt` are together:** suppose `getc` checked the buffer with interrupts on. A key could arrive *between* the check and the `hlt`, and the CPU would then sleep until the *next* key. `sti` only takes effect after the instruction that follows it, so no interrupt can slip in between `sti` and `hlt`.
- **Synchronisation:** the handler can change `write_index` and `line_start` at any moment. `getc` turns interrupts off while it reads and updates the indexes, so they can't change halfway through. The handler itself always runs with interrupts off (it is an interrupt gate). The indexes are `volatile`, so the compiler reads them from memory every time round the loop instead of keeping an old copy in a register.

### readline

```c
u32int readline(char *line, u32int size)
{
    u32int length = 0;
    char c;

    while ((c = getc()) != '\n') {
        if (length + 1 < size)
            line[length++] = c;
    }
    if (size > 0)
        line[length] = '\0';
    return length;
}
```

`readline` reads with `getc` until Enter and returns the line's length:

- It stores at most `size - 1` characters, so there is always room for the `'\0'` that ends the string.
- Extra characters are still read but thrown away, so the next call starts at the next line instead of in the middle of this one.

### Overflow

- One slot is always left empty, so `read_index == write_index` can only mean *empty*, never *full*.
- Ordinary keys are refused once 254 bytes are in use, which keeps the last free slot for `'\n'`. So Enter always works, even after a very long line. A refused key isn't shown on screen.
- Tested by typing `echo` and then 300 `y`s: the line stopped growing at 254 characters, and `echo` printed exactly 249 `y`s.

## Task 3 – The terminal

`source/terminal.c` prints a prompt, reads a line and runs it:

```c
void terminal_run(void)
{
    char line[INPUT_BUFFER_SIZE];

    disable_hardware_interrupts();
    for (;;) {
        fb_set_colour(FB_LIGHT_GREEN, FB_BLACK);
        fb_write_string("myos> ");
        fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
        readline(line, sizeof line);
        disable_hardware_interrupts();
        run_command(line);
    }
}
```

### Commands

The commands live in a table of the worksheet's `struct command`, with a description added for `help`:

```c
struct command {
    const char *name;
    const char *description;
    void (*function)(char *args);
};

static const struct command commands[] = {
    { "help",     "show this list of commands",  command_help },
    { "echo",     "echo [text] prints the text", command_echo },
    { "clear",    "clear the screen",            command_clear },
    { "version",  "show the OS version",         command_version },
    { "shutdown", "turn the computer off",       command_shutdown },
};
```

`function` is a *function pointer*, so `commands[i].function(args)` calls whichever function that entry holds. Adding a command means writing its function and adding one line to the table. Commands that ignore their arguments say so with `(void) args;`, which stops `-Wextra` reporting an unused parameter.

| Command | What it does |
|---|---|
| `help` | lists every command in the table with its description |
| `echo [text]` | prints the text |
| `clear` | clears the screen (`fb_clear`) |
| `version` | prints `Tiny OS 0.2 - UFCFWK-15-2 Worksheet 2` |
| `shutdown` | see below |

`shutdown` prints a message, turns interrupts off and writes `0x2000` to port `0x604`. That port is the ACPI power-management control register on qemu's PC machine, so qemu powers off and exits. On a machine without it, the OS prints "It is now safe to turn off the computer." and halts the CPU.

### Parsing

`run_command` splits the line in place, without copying it:

1. Skip leading spaces. If nothing is left, the line was empty, so return and show a new prompt.
2. Walk to the end of the first word and write `'\0'` over the space after it. `name` is now a string holding only the command.
3. Skip the spaces after it. What is left is `args`, which may be an empty string.
4. Compare `name` with each entry in the table and call the matching function with `args`. There is no C library, so `strings_equal` stands in for `strcmp`.
5. If nothing matches, print `Unknown command: <name>` in red, with a hint to type `help`.

### Interrupts while printing

The keyboard handler and the terminal both write to the screen, and both move the cursor through ports 0x3D4/0x3D5. If a key arrived while a command was printing, the two cursor updates could interleave and leave the cursor in the wrong place. So the terminal keeps interrupts off while it runs a command and prints the prompt; they are only on while `getc` waits for a key. A key pressed in the meantime waits in the keyboard controller and is handled as soon as `getc` turns interrupts back on. In testing, `echo typed ahead` typed while `help` was printing appeared in full after the next prompt.

### Colours

The prompt is light green, command names in `help` are yellow and errors are light red. That covers a small part of the "colour support" extension.

![the myos terminal](screenshots/part2_terminal.png)

## Testing Part 2

Each test typed keys into qemu's curses screen, then checked the result with a screen capture and the log:

| Test | Result |
|---|---|
| `help`, `echo hello world`, `version` | correct output |
| `foo bar` | `Unknown command: foo` in red |
| an empty line, or only spaces | a new prompt and no error |
| `echx`, backspace, `o backspace works` | runs `echo` and prints `backspace works` |
| backspace three times at an empty prompt | the prompt is untouched |
| arrow keys | nothing is typed |
| keys pressed while the OS starts up | they are thrown away, and typing works afterwards |
| a line longer than 80 characters, then 15 backspaces | the cursor moves back up across the wrap |
| `echo` plus 300 characters | 249 kept, and Enter still works |
| commands until the screen is full | the screen scrolls |
| typing while `help` prints | the typed line appears in full after the next prompt |
| waiting 3 seconds for a key | qemu used 0 CPU ticks |
| `shutdown` | qemu exits and `make run` returns to the shell |
| the whole session | only interrupt 33 in the log: no exceptions and no resets |

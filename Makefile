OBJECTS = source/loader.o \
          source/kmain.o \
          source/maths.o \
          drivers/io.o \
          drivers/frame_buffer.o

CC      = gcc
CFLAGS  = -I. -m32 -nostdlib -nostdinc -fno-builtin -fno-stack-protector -fno-pie \
          -nostartfiles -nodefaultlibs -Wall -Wextra -Werror -c
LDFLAGS = -T ./source/link.ld -melf_i386 -z noexecstack
AS      = nasm
ASFLAGS = -f elf

QEMU_LOG ?= -d cpu -D logQ.txt -dfilter 0x100000..0x1fffff

all: os.iso

kernel.elf: $(OBJECTS) source/link.ld
	ld $(LDFLAGS) $(OBJECTS) -o kernel.elf

os.iso: kernel.elf iso/boot/grub/menu.lst iso/boot/grub/stage2_eltorito
	cp kernel.elf iso/boot/kernel.elf
	genisoimage -R \
	            -b boot/grub/stage2_eltorito \
	            -no-emul-boot \
	            -boot-load-size 4 \
	            -A os \
	            -input-charset utf8 \
	            -quiet \
	            -boot-info-table \
	            -o os.iso \
	            iso

run: os.iso
	@test $$(tput cols) -ge 80 -a $$(tput lines) -ge 25 || \
	    { echo "The terminal is $$(tput cols)x$$(tput lines). Make it at least 80x25, then run make run again."; exit 1; }
	qemu-system-i386 -display curses -boot d -cdrom os.iso -m 32 $(QEMU_LOG)

stop:
	pkill -u "$$(id -u)" qemu-system || echo "qemu is not running"

source/kmain.o: drivers/frame_buffer.h source/maths.h
source/maths.o: source/maths.h
drivers/frame_buffer.o: drivers/frame_buffer.h drivers/io.h

%.o: %.c
	$(CC) $(CFLAGS) $< -o $@

%.o: %.asm
	$(AS) $(ASFLAGS) $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) $< -o $@

clean:
	rm -f source/*.o drivers/*.o kernel.elf iso/boot/kernel.elf os.iso logQ.txt

.PHONY: all run stop clean

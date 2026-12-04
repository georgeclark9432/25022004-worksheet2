#include "interrupts.h"
#include "pic.h"
#include "io.h"
#include "frame_buffer.h"
#include "keyboard.h"
#include "input.h"

#define INTERRUPTS_DESCRIPTOR_COUNT 256
#define INTERRUPTS_KEYBOARD         33
#define KERNEL_CODE_SEGMENT         0x08
#define IDT_PRESENT                 0x80
#define IDT_32BIT_INTERRUPT_GATE    0x0E

static struct IDTDescriptor idt_descriptors[INTERRUPTS_DESCRIPTOR_COUNT];
static struct IDT idt;
static u8int extended_key = 0;

static void interrupts_init_descriptor(s32int index, u32int address)
{
    idt_descriptors[index].offset_high = (address >> 16) & 0xFFFF;
    idt_descriptors[index].offset_low = address & 0xFFFF;
    idt_descriptors[index].segment_selector = KERNEL_CODE_SEGMENT;
    idt_descriptors[index].reserved = 0x00;
    idt_descriptors[index].type_and_attr = IDT_PRESENT | IDT_32BIT_INTERRUPT_GATE;
}

void interrupts_install_idt(void)
{
    interrupts_init_descriptor(INTERRUPTS_KEYBOARD, (u32int) interrupt_handler_33);

    idt.address = (u32int) &idt_descriptors;
    idt.size = sizeof(struct IDTDescriptor) * INTERRUPTS_DESCRIPTOR_COUNT - 1;
    load_idt((u32int) &idt);

    pic_remap(PIC_1_OFFSET, PIC_2_OFFSET);
    keyboard_flush();

    outb(PIC_1_DATA, inb(PIC_1_DATA) & ~(1 << 1));
}

static void keyboard_interrupt(void)
{
    u8int input;
    u8int ascii;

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
}

void interrupt_handler(__attribute__((unused)) struct cpu_state cpu, u32int interrupt,
                       __attribute__((unused)) struct stack_state stack)
{
    switch (interrupt) {
    case INTERRUPTS_KEYBOARD:
        keyboard_interrupt();
        pic_acknowledge(interrupt);
        break;
    default:
        break;
    }
}

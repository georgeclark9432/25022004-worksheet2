#include "input.h"
#include "hardware_interrupt_enabler.h"

static char buffer[INPUT_BUFFER_SIZE];
static volatile u32int read_index = 0;
static volatile u32int line_start = 0;
static volatile u32int write_index = 0;

static u32int next(u32int index)
{
    return (index + 1) % INPUT_BUFFER_SIZE;
}

static u32int used(void)
{
    return (write_index + INPUT_BUFFER_SIZE - read_index) % INPUT_BUFFER_SIZE;
}

u8int input_add(char c)
{
    u32int limit = c == '\n' ? INPUT_BUFFER_SIZE - 1 : INPUT_BUFFER_SIZE - 2;

    if (used() >= limit)
        return 0;

    buffer[write_index] = c;
    write_index = next(write_index);
    if (c == '\n')
        line_start = write_index;
    return 1;
}

u8int input_remove_last(void)
{
    if (write_index == line_start)
        return 0;

    write_index = (write_index + INPUT_BUFFER_SIZE - 1) % INPUT_BUFFER_SIZE;
    return 1;
}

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

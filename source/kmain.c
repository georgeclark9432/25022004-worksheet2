#include "drivers/frame_buffer.h"
#include "drivers/interrupts.h"
#include "terminal.h"

void kmain(void) {
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_clear();

    for (int x = 0; x < FB_WIDTH; x++)
        fb_write_cell(x, ' ', FB_WHITE, FB_BLUE);
    fb_move(2, 0);
    fb_set_colour(FB_WHITE, FB_BLUE);
    fb_write_string("Tiny OS - Worksheet 2 Part 2");

    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_move(0, 2);
    fb_write_string("Type help to see the commands.\n\n");

    interrupts_install_idt();
    terminal_run();
}

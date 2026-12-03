#include "drivers/frame_buffer.h"
#include "maths.h"

static void write_heading(const char *text) {
    fb_set_colour(FB_YELLOW, FB_BLACK);
    fb_write_string(text);
    fb_newline();
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
}

static void write_result(const char *label, int value) {
    fb_write_string(label);
    fb_set_colour(FB_LIGHT_GREEN, FB_BLACK);
    fb_write_int(value);
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_newline();
}

void kmain(void) {
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_clear();

    fb_set_colour(FB_WHITE, FB_BLUE);
    for (int x = 0; x < FB_WIDTH; x++)
        fb_write_cell(x, ' ', FB_WHITE, FB_BLUE);
    fb_move(2, 0);
    fb_write_string("Tiny OS - Worksheet 2 Part 1");

    fb_move(0, 2);
    write_heading("Task 2: C functions");
    write_result("  sum_of_three(1, 2, 3) = ", sum_of_three(1, 2, 3));
    write_result("  factorial(5)          = ", factorial(5));
    write_result("  fibonacci(10)         = ", fibonacci(10));

    fb_newline();
    write_heading("Task 3: framebuffer API");
    write_result("  fb_write_int(-42)     -> ", -42);
    fb_write_string("  fb_write_hex(...)     -> ");
    fb_set_colour(FB_LIGHT_GREEN, FB_BLACK);
    fb_write_hex(0xCAFEBABE);
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_newline();

    fb_write_string("  16 colours:             ");
    for (unsigned char c = 0; c < 16; c++) {
        fb_set_colour(c < 8 ? FB_WHITE : FB_BLACK, c);
        fb_write_char("0123456789ABCDEF"[c]);
        fb_write_char(' ');
    }
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);

    fb_move(50, 16);
    fb_set_colour(FB_LIGHT_CYAN, FB_BLACK);
    fb_write_string("fb_move(50, 16)");

    fb_move(60, FB_HEIGHT - 1);
    fb_set_colour(FB_BLACK, FB_LIGHT_GREY);
    fb_write_string("fb_move(60, 24)");

    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_move(2, 18);
    fb_write_string("The hardware cursor was moved here -> ");
}

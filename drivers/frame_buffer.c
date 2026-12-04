#include "frame_buffer.h"
#include "io.h"

#define FB_ADDRESS           0x000B8000
#define FB_COMMAND_PORT      0x3D4
#define FB_DATA_PORT         0x3D5
#define FB_HIGH_BYTE_COMMAND 14
#define FB_LOW_BYTE_COMMAND  15

static volatile unsigned short *const fb = (volatile unsigned short *) FB_ADDRESS;
static unsigned short cursor_x = 0;
static unsigned short cursor_y = 0;
static unsigned char colour = (FB_BLACK << 4) | FB_LIGHT_GREY;

static unsigned short make_cell(char c, unsigned char attribute) {
    return (unsigned short) (attribute << 8) | (unsigned char) c;
}

static void update_cursor(void) {
    fb_move_cursor(cursor_y * FB_WIDTH + cursor_x);
}

static void scroll(void) {
    for (unsigned int i = 0; i < FB_WIDTH * (FB_HEIGHT - 1); i++)
        fb[i] = fb[i + FB_WIDTH];
    for (unsigned int i = FB_WIDTH * (FB_HEIGHT - 1); i < FB_WIDTH * FB_HEIGHT; i++)
        fb[i] = make_cell(' ', colour);
}

void fb_write_cell(unsigned int i, char c, unsigned char fg, unsigned char bg) {
    fb[i] = make_cell(c, ((bg & 0x0F) << 4) | (fg & 0x0F));
}

void fb_move_cursor(unsigned short pos) {
    outb(FB_COMMAND_PORT, FB_HIGH_BYTE_COMMAND);
    outb(FB_DATA_PORT, (pos >> 8) & 0x00FF);
    outb(FB_COMMAND_PORT, FB_LOW_BYTE_COMMAND);
    outb(FB_DATA_PORT, pos & 0x00FF);
}

void fb_clear(void) {
    for (unsigned int i = 0; i < FB_WIDTH * FB_HEIGHT; i++)
        fb[i] = make_cell(' ', colour);
    cursor_x = 0;
    cursor_y = 0;
    update_cursor();
}

void fb_set_colour(unsigned char fg, unsigned char bg) {
    colour = ((bg & 0x0F) << 4) | (fg & 0x0F);
}

void fb_move(unsigned short x, unsigned short y) {
    cursor_x = x < FB_WIDTH ? x : FB_WIDTH - 1;
    cursor_y = y < FB_HEIGHT ? y : FB_HEIGHT - 1;
    update_cursor();
}

void fb_newline(void) {
    cursor_x = 0;
    if (cursor_y == FB_HEIGHT - 1)
        scroll();
    else
        cursor_y++;
    update_cursor();
}

void fb_write_char(char c) {
    if (c == '\n') {
        fb_newline();
        return;
    }
    fb[cursor_y * FB_WIDTH + cursor_x] = make_cell(c, colour);
    if (cursor_x == FB_WIDTH - 1) {
        fb_newline();
    } else {
        cursor_x++;
        update_cursor();
    }
}

void fb_backspace(void) {
    if (cursor_x > 0) {
        cursor_x--;
    } else if (cursor_y > 0) {
        cursor_y--;
        cursor_x = FB_WIDTH - 1;
    } else {
        return;
    }
    fb[cursor_y * FB_WIDTH + cursor_x] = make_cell(' ', colour);
    update_cursor();
}

int fb_write(const char *buf, unsigned int len) {
    for (unsigned int i = 0; i < len; i++)
        fb_write_char(buf[i]);
    return len;
}

void fb_write_string(const char *s) {
    while (*s)
        fb_write_char(*s++);
}

void fb_write_int(int n) {
    char digits[10];
    int count = 0;
    unsigned int value = n < 0 ? -(unsigned int) n : (unsigned int) n;

    if (n < 0)
        fb_write_char('-');
    do {
        digits[count++] = '0' + value % 10;
        value /= 10;
    } while (value > 0);
    while (count > 0)
        fb_write_char(digits[--count]);
}

void fb_write_hex(unsigned int n) {
    const char *hex = "0123456789ABCDEF";
    fb_write_string("0x");
    for (int shift = 28; shift >= 0; shift -= 4)
        fb_write_char(hex[(n >> shift) & 0xF]);
}

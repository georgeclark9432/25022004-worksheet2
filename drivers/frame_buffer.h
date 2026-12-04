#ifndef INCLUDE_FRAME_BUFFER_H
#define INCLUDE_FRAME_BUFFER_H

#define FB_WIDTH  80
#define FB_HEIGHT 25

#define FB_BLACK         0
#define FB_BLUE          1
#define FB_GREEN         2
#define FB_CYAN          3
#define FB_RED           4
#define FB_MAGENTA       5
#define FB_BROWN         6
#define FB_LIGHT_GREY    7
#define FB_DARK_GREY     8
#define FB_LIGHT_BLUE    9
#define FB_LIGHT_GREEN   10
#define FB_LIGHT_CYAN    11
#define FB_LIGHT_RED     12
#define FB_LIGHT_MAGENTA 13
#define FB_YELLOW        14
#define FB_WHITE         15

void fb_write_cell(unsigned int i, char c, unsigned char fg, unsigned char bg);
void fb_move_cursor(unsigned short pos);

void fb_clear(void);
void fb_set_colour(unsigned char fg, unsigned char bg);
void fb_move(unsigned short x, unsigned short y);
void fb_newline(void);
void fb_write_char(char c);
void fb_backspace(void);
int fb_write(const char *buf, unsigned int len);
void fb_write_string(const char *s);
void fb_write_int(int n);
void fb_write_hex(unsigned int n);

#endif

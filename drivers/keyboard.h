#ifndef INCLUDE_KEYBOARD_H
#define INCLUDE_KEYBOARD_H

#include "drivers/type.h"

#define KEYBOARD_MAX_ASCII       83
#define KEYBOARD_STATUS_PORT     0x64
#define KEYBOARD_OUTPUT_FULL     0x01
#define KEYBOARD_RELEASE_BIT     0x80
#define KEYBOARD_EXTENDED_PREFIX 0xE0

u8int keyboard_read_scan_code(void);
void keyboard_flush(void);
u8int keyboard_scan_code_to_ascii(u8int scan_code);

#endif

#ifndef INCLUDE_INPUT_H
#define INCLUDE_INPUT_H

#include "type.h"

#define INPUT_BUFFER_SIZE 256

u8int input_add(char c);
u8int input_remove_last(void);

char getc(void);
u32int readline(char *line, u32int size);

#endif

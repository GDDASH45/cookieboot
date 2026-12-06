#ifndef VGA_H
#define VGA_H

#include <stdint.h>

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

#define VGA_COLOR_BLACK   0x00
#define VGA_COLOR_WHITE   0x0F
#define VGA_COLOR_GREEN   0x0A
#define VGA_COLOR_RED     0x0C
#define VGA_COLOR_YELLOW  0x0E

void vga_init(void);
void vga_clear(uint8_t color);
void vga_putchar(char c, uint8_t color);
void vga_print(const char *str, uint8_t color);

#endif

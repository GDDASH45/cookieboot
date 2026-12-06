#include <stdint.h>
#include "vga.h"
#include "io.h"

#define VGA_MEMORY ((volatile uint16_t *)0xB8000)

static uint16_t cursor_x;
static uint16_t cursor_y;

static void vga_write_register(uint16_t port, uint8_t index, uint8_t value)
{
    outb(port, index);
    outb(port + 1, value);
}

void vga_init(void)
{
    /*
     * Enable VGA color text mode.
     * Mode 03h is normally established by the
     * platform firmware before our BIOS runs.
     */
    outb(0x3C4, 0x01);
    outb(0x3C5, inb(0x3C5) & 0xDF);

    /*
     * Select color CRT controller.
     */
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x0D);

    cursor_x = 0;
    cursor_y = 0;
}

void vga_clear(uint8_t color)
{
    uint16_t attribute = (uint16_t)color << 8;

    for (uint32_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
    {
        VGA_MEMORY[i] = attribute | ' ';
    }

    cursor_x = 0;
    cursor_y = 0;
}

static void vga_scroll(void)
{
    for (uint32_t y = 1; y < VGA_HEIGHT; y++)
    {
        for (uint32_t x = 0; x < VGA_WIDTH; x++)
        {
            VGA_MEMORY[(y - 1) * VGA_WIDTH + x] =
                VGA_MEMORY[y * VGA_WIDTH + x];
        }
    }

    for (uint32_t x = 0; x < VGA_WIDTH; x++)
    {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = 0x0720;
    }

    cursor_y = VGA_HEIGHT - 1;
}

void vga_putchar(char c, uint8_t color)
{
    if (c == '\n')
    {
        cursor_x = 0;
        cursor_y++;
    }
    else if (c == '\r')
    {
        cursor_x = 0;
    }
    else if (c == '\b')
    {
        if (cursor_x > 0)
            cursor_x--;
    }
    else
    {
        VGA_MEMORY[cursor_y * VGA_WIDTH + cursor_x] =
            ((uint16_t)color << 8) | (uint8_t)c;

        cursor_x++;
    }

    if (cursor_x >= VGA_WIDTH)
    {
        cursor_x = 0;
        cursor_y++;
    }

    if (cursor_y >= VGA_HEIGHT)
        vga_scroll();
}

void vga_print(const char *str, uint8_t color)
{
    while (*str)
        vga_putchar(*str++, color);
}

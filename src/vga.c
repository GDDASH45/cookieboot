#include <stdint.h>
#include "vga.h"
#include "io.h"

/*
 * VGA text memory is at physical 0xB8000. In real mode, use GS=0xB800
 * and offsets within the segment rather than an offset of 0xB8000
 * through DS=0.
 */
static uint16_t cursor_x;
static uint16_t cursor_y;

static inline void vga_set_segment(void)
{
    __asm__ volatile (
        "movw $0xB800, %%ax\n"
        "movw %%ax, %%gs"
        :
        :
        : "eax"
    );
}

static inline void vga_store(uint32_t index, uint16_t value)
{
    uint32_t offset = index * 2;

    __asm__ volatile (
        "movw %1, %%gs:(%0)"
        :
        : "r"(offset), "r"(value)
        : "memory"
    );
}

static inline uint16_t vga_load(uint32_t index)
{
    uint32_t offset = index * 2;
    uint16_t value;

    __asm__ volatile (
        "movw %%gs:(%1), %0"
        : "=r"(value)
        : "r"(offset)
        : "memory"
    );

    return value;
}

void vga_init(void)
{
    /*
     * Rely on the VGA text mode established by the platform.
     * Do not reprogram VGA registers during early firmware bring-up.
     */
    vga_set_segment();

    cursor_x = 0;
    cursor_y = 0;
}

void vga_clear(uint8_t color)
{
    uint16_t cell = ((uint16_t)color << 8) | ' ';

    for (uint32_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        vga_store(i, cell);

    cursor_x = 0;
    cursor_y = 0;
}

static void vga_scroll(void)
{
    for (uint32_t y = 1; y < VGA_HEIGHT; y++)
    {
        for (uint32_t x = 0; x < VGA_WIDTH; x++)
        {
            uint32_t dst = (y - 1) * VGA_WIDTH + x;
            uint32_t src = y * VGA_WIDTH + x;

            vga_store(dst, vga_load(src));
        }
    }

    for (uint32_t x = 0; x < VGA_WIDTH; x++)
        vga_store((VGA_HEIGHT - 1) * VGA_WIDTH + x, 0x0720);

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
        uint16_t cell = ((uint16_t)color << 8) | (uint8_t)c;
        vga_store(cursor_y * VGA_WIDTH + cursor_x, cell);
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

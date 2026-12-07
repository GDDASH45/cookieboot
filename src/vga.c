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

static void vga_write_indexed(uint16_t index_port, uint8_t index,
                              uint8_t value)
{
    outb(index_port, index);
    outb((uint16_t)(index_port + 1), value);
}

static void vga_write_attribute(uint8_t index, uint8_t value)
{
    (void)inb(0x3DA);
    outb(0x3C0, index);
    outb(0x3C0, value);
}

/*
 * Initialize standard VGA mode 03h (80x25 color text).
 * This BIOS replaces the platform BIOS, so the VGA option ROM has not
 * necessarily been run and the display timings cannot be assumed.
 */
static void vga_set_mode_03(void)
{
    static const uint8_t sequencer[5] = {
        0x03, 0x00, 0x03, 0x00, 0x02
    };

    static const uint8_t crtc[25] = {
        0x5F, 0x4F, 0x50, 0x82, 0x54,
        0x80, 0xBF, 0x1F, 0x00, 0x4F,
        0x0D, 0x0E, 0x00, 0x00, 0x00,
        0x00, 0x9C, 0x0E, 0x8F, 0x28,
        0x1F, 0x96, 0xB9, 0xA3, 0xFF
    };

    static const uint8_t graphics[9] = {
        0x00, 0x00, 0x00, 0x00, 0x00,
        0x10, 0x0E, 0x00, 0xFF
    };

    static const uint8_t attributes[21] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x0C, 0x00, 0x0F, 0x08, 0x00
    };

    /* Hold the sequencer in reset while programming its registers. */
    vga_write_indexed(0x3C4, 0x00, 0x01);

    /* Select color I/O, enable RAM, and select the 25.175 MHz clock. */
    outb(0x3C2, 0x63);
    for (uint8_t i = 1; i < 5; i++)
        vga_write_indexed(0x3C4, i, sequencer[i]);
    vga_write_indexed(0x3C4, 0x00, sequencer[0]);

    /* Unlock CRTC registers 0-7. */
    outb(0x3D4, 0x11);
    outb(0x3D5, (uint8_t)(inb(0x3D5) & 0x7F));

    for (uint8_t i = 0; i < 25; i++)
        vga_write_indexed(0x3D4, i, crtc[i]);

    for (uint8_t i = 0; i < 9; i++)
        vga_write_indexed(0x3CE, i, graphics[i]);

    for (uint8_t i = 0; i < 21; i++)
        vga_write_attribute(i, attributes[i]);

    /* Re-enable attribute-controller display output. */
    (void)inb(0x3DA);
    outb(0x3C0, 0x20);
}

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
    vga_set_mode_03();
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

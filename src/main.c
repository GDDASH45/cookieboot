#include <stdint.h>

#define VGA_MEMORY ((volatile uint16_t *)0xB8000)

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

#define COLOR_NORMAL  0x07
#define COLOR_SUCCESS 0x0A
#define COLOR_ERROR   0x0C
#define COLOR_TITLE   0x0F

static uint16_t cursor_x = 0;
static uint16_t cursor_y = 0;

static void vga_clear(void)
{
    for (uint16_t y = 0; y < VGA_HEIGHT; y++)
    {
        for (uint16_t x = 0; x < VGA_WIDTH; x++)
        {
            VGA_MEMORY[y * VGA_WIDTH + x] =
                ((uint16_t)COLOR_NORMAL << 8) | ' ';
        }
    }

    cursor_x = 0;
    cursor_y = 0;
}

static void vga_putchar(char c, uint8_t color)
{
    if (c == '\n')
    {
        cursor_x = 0;
        cursor_y++;
        return;
    }

    if (cursor_x >= VGA_WIDTH)
    {
        cursor_x = 0;
        cursor_y++;
    }

    if (cursor_y >= VGA_HEIGHT)
    {
        cursor_y = 0;
    }

    VGA_MEMORY[cursor_y * VGA_WIDTH + cursor_x] =
        ((uint16_t)color << 8) | (uint8_t)c;

    cursor_x++;
}

static void vga_print(const char *str, uint8_t color)
{
    while (*str)
    {
        vga_putchar(*str++, color);
    }
}

void bios_main(void)
{
    vga_clear();

    vga_print("CookieBIOS", COLOR_TITLE);
    vga_print("\n", COLOR_NORMAL);

    vga_print("------------------------------\n", COLOR_NORMAL);

    vga_print("Firmware initialization started.\n", COLOR_NORMAL);

    vga_print("[ OK ] C firmware initialized.\n", COLOR_SUCCESS);

    vga_print("[ OK ] VGA text output available.\n", COLOR_SUCCESS);

    vga_print("\nCookieBIOS is running.\n", COLOR_TITLE);

    for (;;)
    {
        __asm__ volatile ("cli; hlt");
    }
}

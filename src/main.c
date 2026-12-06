#include "vga.h"

void bios_main(void)
{
    vga_init();
    vga_clear(VGA_COLOR_BLACK);

    vga_print("CookieBIOS\n", VGA_COLOR_WHITE);
    vga_print("------------------------------\n", VGA_COLOR_WHITE);

    vga_print("[ OK ] VGA initialized\n", VGA_COLOR_GREEN);
    vga_print("[ OK ] Firmware core running\n", VGA_COLOR_GREEN);

    vga_print("\nWelcome to CookieBIOS!\n", VGA_COLOR_YELLOW);

    for (;;)
        __asm__ volatile ("cli; hlt");
}
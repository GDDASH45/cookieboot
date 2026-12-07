#include "vga.h"
#include "vga_post.h"

static void debug_putc(char c)
{
    __asm__ volatile (
        "outb %0, $0xE9"
        :
        : "a"(c)
    );
}

void bios_main(void)
{
    debug_putc('M');

    if (vga_post_init())
        debug_putc('P');
    else
        debug_putc('p');

    vga_init();
    debug_putc('V');

    vga_clear(VGA_COLOR_BLACK);
    debug_putc('C');

    vga_print("CookieBIOS\n", VGA_COLOR_WHITE);
    vga_print("------------------------------\n", VGA_COLOR_WHITE);

    vga_print("[ OK ] VGA initialized\n", VGA_COLOR_GREEN);
    vga_print("[ OK ] Firmware core running\n", VGA_COLOR_GREEN);

    vga_print("\nWelcome to CookieBIOS!\n", VGA_COLOR_YELLOW);

    debug_putc('!');

    for (;;)
        __asm__ volatile ("cli; hlt");
}

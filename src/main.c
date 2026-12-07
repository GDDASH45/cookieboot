#include "vga.h"
#include "vga_post.h"
#include "boot.h"
#include "interrupts.h"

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
    bios_interrupts_init();
    debug_putc('V');

    debug_putc('B');
    boot_menu();

    for (;;)
        __asm__ volatile ("cli; hlt");
}

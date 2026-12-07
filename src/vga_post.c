#include <stdint.h>
#include "io.h"
#include "pci.h"
#include "vga_post.h"

#define VGA_ROM_SEGMENT 0xC000
#define VGA_ROM_LIMIT   0x10000

static uint8_t vga_rom_read8(uint32_t offset)
{
    uint8_t value;

    __asm__ volatile (
        "movl %1, %%edx\n"
        "pushw %%fs\n"
        "movw $0xC000, %%ax\n"
        "movw %%ax, %%fs\n"
        "movb %%fs:(%%edx), %0\n"
        "popw %%fs"
        : "=q"(value)
        : "r"(offset)
        : "eax", "edx", "memory"
    );

    return value;
}

static uint16_t vga_rom_read16(uint32_t offset)
{
    return (uint16_t)(vga_rom_read8(offset)
        | ((uint16_t)vga_rom_read8(offset + 1) << 8));
}

static int vga_rom_validate(uint16_t *rom_size, uint16_t *pnp_offset)
{
    if (vga_rom_read16(0) != 0xAA55)
        return 0;

    uint32_t size = (uint32_t)vga_rom_read8(2) * 512;
    if (size < 512 || size > VGA_ROM_LIMIT)
        return 0;

    uint8_t checksum = 0;
    for (uint32_t i = 0; i < size; i++)
        checksum = (uint8_t)(checksum + vga_rom_read8(i));

    if (checksum != 0)
        return 0;

    uint16_t pnp = vga_rom_read16(0x1A);
    if (pnp && pnp < size - 4
        && vga_rom_read8(pnp) == '$'
        && vga_rom_read8(pnp + 1) == 'P'
        && vga_rom_read8(pnp + 2) == 'n'
        && vga_rom_read8(pnp + 3) == 'P')
        *pnp_offset = pnp;
    else
        *pnp_offset = 0;

    *rom_size = (uint16_t)size;
    return 1;
}

static void vga_call_option_rom(uint16_t bdf)
{
    /*
     * PCI VGA option-ROM entry convention:
     * AX = PCI BDF, BX = DX = FFFFh, ES:DI = system BIOS PnP pointer.
     * CookieBIOS does not publish a PnP BIOS structure yet, so ES:DI is
     * null. The far-call bytes encode the 16:16 pointer C000:0003.
     *
     * Save all general and segment registers around the option ROM.
     */
    __asm__ volatile (
        "movw %0, %%ax\n"
        "pushw %%ax\n"
        "pushal\n"
        "pushw %%ds\n"
        "pushw %%es\n"
        "pushw %%fs\n"
        "pushw %%gs\n"
        "movw 40(%%esp), %%ax\n"
        "movw $0xF000, %%cx\n"
        "movw %%cx, %%es\n"
        "movw $0xFFFF, %%bx\n"
        "movw $0xFFFF, %%dx\n"
        "xorw %%di, %%di\n"
        "sti\n"
        ".byte 0x9A\n"
        ".word 0x0003, 0xC000\n"
        "cli\n"
        "popw %%gs\n"
        "popw %%fs\n"
        "popw %%es\n"
        "popw %%ds\n"
        "popal\n"
        "leal 2(%%esp), %%esp"
        :
        : "m"(bdf)
        : "memory", "cc"
    );
}

int vga_post_init(void)
{
    uint16_t bdf;
    uint16_t rom_size;
    uint16_t pnp_offset;

    if (!pci_find_vga(&bdf))
        return 0;

    if (!pci_map_vga_rom(bdf))
        return 0;

    if (!vga_rom_validate(&rom_size, &pnp_offset))
        return 0;

    (void)rom_size;
    (void)pnp_offset;
    vga_call_option_rom(bdf);

    /*
     * SeaVGABIOS installs INT 10h while its option ROM initializes.
     * Select standard 80x25 color text mode through that service.
     */
    __asm__ volatile (
        "movw $0x0003, %%ax\n"
        "int $0x10"
        :
        :
        : "eax", "memory", "cc"
    );

    return 1;
}

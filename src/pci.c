#include <stdint.h>
#include "io.h"
#include "pci.h"

#define PCI_CONFIG_ADDRESS 0x0CF8
#define PCI_CONFIG_DATA    0x0CFC
#define PCI_COMMAND        0x04
#define PCI_CLASS_REVISION 0x08
#define PCI_HEADER_TYPE    0x0E
#define PCI_ROM_ADDRESS    0x30

#define PCI_COMMAND_IO     0x0001
#define PCI_COMMAND_MEMORY 0x0002

static uint32_t pci_config_read(uint16_t bdf, uint8_t offset)
{
    uint32_t address = 0x80000000UL
        | ((uint32_t)bdf << 8)
        | (offset & 0xFC);

    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

static void pci_config_write(uint16_t bdf, uint8_t offset, uint32_t value)
{
    uint32_t address = 0x80000000UL
        | ((uint32_t)bdf << 8)
        | (offset & 0xFC);

    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, value);
}

static uint16_t pci_config_read16(uint16_t bdf, uint8_t offset)
{
    uint32_t value = pci_config_read(bdf, offset);
    return (uint16_t)(value >> ((offset & 2) * 8));
}

static uint8_t pci_config_read8(uint16_t bdf, uint8_t offset)
{
    uint32_t value = pci_config_read(bdf, offset);
    return (uint8_t)(value >> ((offset & 3) * 8));
}

int pci_find_vga(uint16_t *result)
{
    for (uint8_t device = 0; device < 32; device++)
    {
        uint16_t bdf = (uint16_t)(device << 3);
        uint32_t identity = pci_config_read(bdf, 0x00);

        if ((identity & 0xFFFF) == 0xFFFF)
            continue;

        uint8_t header = pci_config_read8(bdf, PCI_HEADER_TYPE);
        uint8_t functions = (header & 0x80) ? 8 : 1;

        for (uint8_t function = 0; function < functions; function++)
        {
            bdf = (uint16_t)((device << 3) | function);
            identity = pci_config_read(bdf, 0x00);

            if ((identity & 0xFFFF) == 0xFFFF)
                continue;

            uint32_t class_revision =
                pci_config_read(bdf, PCI_CLASS_REVISION);

            /* PCI class 03h: display controller. */
            if ((class_revision >> 24) != 0x03)
                continue;

            *result = bdf;
            return 1;
        }
    }

    return 0;
}

int pci_map_vga_rom(uint16_t bdf)
{
    uint32_t command = pci_config_read16(bdf, PCI_COMMAND);
    pci_config_write(bdf, PCI_COMMAND,
                     (command | PCI_COMMAND_IO | PCI_COMMAND_MEMORY));

    /*
     * Map the VGA option ROM at its conventional legacy address.
     * C0000-CFFFF is reserved for the VGA expansion ROM.
     */
    pci_config_write(bdf, PCI_ROM_ADDRESS, 0x000C0001);

    uint32_t rom_bar = pci_config_read(bdf, PCI_ROM_ADDRESS);
    if ((rom_bar & 0xFFFFF800UL) != 0x000C0000UL)
        return 0;

    return (rom_bar & 1) != 0;
}

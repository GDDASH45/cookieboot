#ifndef COOKIEBIOS_PCI_H
#define COOKIEBIOS_PCI_H

#include <stdint.h>

int pci_find_vga(uint16_t *bdf);
int pci_map_vga_rom(uint16_t bdf);

#endif

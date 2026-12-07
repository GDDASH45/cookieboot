#ifndef COOKIEBIOS_FAT_H
#define COOKIEBIOS_FAT_H

#include <stdint.h>

/*
 * Locate and load \\BOOT\\BOOT.CFI from an ATA disk.
 * The CFI image is loaded at 1000:0000. On success this function
 * transfers control there and does not return.
 */
int fat_boot_cfi(uint16_t io, uint16_t control,
                 uint8_t drive, uint8_t bios_drive);

#endif

# CookieBoot

CookieBoot is an open-source x86 BIOS firmware project written in C and GNU
Assembly. The current target is a 128 KiB legacy BIOS ROM for PC-compatible
hardware and QEMU.

## Current implementation

- 16-bit real-mode reset vector at physical address `0xFFFF0`
- Reset-vector far jump to `F000:0000`
- Real-mode entry point with initialized segment registers and stack
- Freestanding C entry point (`bios_main`) built with GCC `-m16`
- PCI bus-0 display-controller discovery
- VGA PCI expansion-ROM mapping, signature/checksum validation, and initialization
- INT 10h mode 03h request through the initialized VGA option ROM
- Legacy IDE primary/secondary channel probing for ATA and ATAPI devices
- Discovery-ordered boot menu with keyboard navigation
- ATA LBA28 sector-zero read and boot-sector signature validation
- Transfer of control to a selected ATA boot sector at `0000:7C00`
- VGA text output using the VGA text buffer at physical `0xB8000`
- Port I/O helpers
- 128 KiB ROM image generation

The VGA text driver uses `GS=0xB800` and offsets within that segment. It must
not dereference `0xB8000` through `DS=0` in real mode.

## Build

Requirements: GCC with `-m16` support, GNU binutils, Make, and the usual
host build utilities.

```sh
make -j3
```

The generated files are:

- `build/cookiebios.elf` — linked firmware ELF
- `build/cookiebios.bin` — 128 KiB ROM image

## Run in QEMU

```sh
qemu-system-i386 \
    -machine pc \
    -m 32M \
    -vga std \
    -bios build/cookiebios.bin \
    -no-reboot
```

For early debug output on QEMU's debug console, add `-debugcon stdio`. The
firmware can write bytes to I/O port `0xE9`.

## Status

This is an early firmware bring-up project, not yet a complete PC BIOS. Floppy,
USB, and NVMe discovery are not implemented. ATAPI devices are detected and
listed, but El Torito CD-ROM boot is not implemented. Full BIOS interrupt
services and memory detection also remain to be implemented.

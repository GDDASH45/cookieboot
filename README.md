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
- FAT12, FAT16, and FAT32 volume detection on ATA disks (superfloppy and primary MBR partitions)
- FAT root and subdirectory traversal to locate `\\BOOT\\BOOT.CFI`
- Cluster-chain loading of the CFI image at physical `0x10000` (`1000:0000`)
- 32-bit protected-mode transition with flat code/data segments and paging disabled
- Transfer of control to a raw 32-bit CFI flat binary at physical `0x10000` with a defined register handoff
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
listed, but El Torito boot is not implemented. FAT support currently reads
512-byte sectors through legacy ATA PIO, supports superfloppy volumes and
primary MBR partitions, and does not yet support extended/logical partitions,
GPT, LBA48, or filesystem writes. CFI images are raw 32-bit x86 flat binaries (not ELF), limited to 448 KiB,
loaded at physical `0x10000`, and entered there in 32-bit protected mode.
The handoff ABI is documented in `include/cfi.h`: `EAX` contains the `CFI1`
magic, `EBX` contains the BIOS drive number, `ESP` is `0x90000`, flat
segments are loaded, paging is disabled, and interrupts remain disabled.
CFI code must install its own IDT before enabling interrupts. Full BIOS interrupt
services and memory detection also remain to be implemented.


## Building a CFI application

The `cfi/` directory contains the 32-bit CFI application startup and runtime.
Place application C source files in that directory and define the entry point
with the CFI ABI:

```c
#include "cfi.h"

void CFI_ENTRY cfi_main(void)
{
    /* Application boot logic. */
    ExitBootServices();
}
```

Build it from the repository root with:

```sh
make -C cfi -j3
```

The result is `cfi/build/BOOT.CFI`, a raw 32-bit flat binary suitable for
`\\BOOT\\BOOT.CFI` on a supported FAT volume. The startup stub clears BSS,
calls `cfi_main()`, and calls `ExitBootServices()` if the entry function
returns. `ExitBootServices()` currently disables interrupts and halts; it is
a terminal endpoint, not a UEFI-style memory-map operation or an OS jump.

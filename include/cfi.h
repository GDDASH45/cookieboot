#ifndef COOKIEBIOS_CFI_H
#define COOKIEBIOS_CFI_H

/* CookieBoot CFI flat-binary handoff ABI. */
#define CFI_HANDOFF_MAGIC 0x31494643
#define CFI_LOAD_ADDRESS  0x00010000
#define CFI_STACK_TOP     0x00090000

#define CFI_CODE_SELECTOR 0x08
#define CFI_DATA_SELECTOR 0x10

/*
 * CFI images are raw 32-bit x86 flat binaries, not ELF files.
 * Byte zero is the entry point and is loaded at physical 0x10000.
 *
 * On entry:
 *   CPU mode:       32-bit protected mode
 *   CS:             0x08, flat 4 GiB code segment
 *   DS/ES/FS/GS/SS: 0x10, flat 4 GiB data segments
 *   EIP:            0x00010000
 *   ESP:            0x00090000
 *   EAX:            CFI_HANDOFF_MAGIC ("CFI1")
 *   EBX:            BIOS boot drive number (e.g. 0x80)
 *   EFLAGS.IF:      0 (interrupts disabled)
 *   Paging:         disabled; linear addresses equal physical addresses
 *
 * The BIOS does not provide real-mode interrupt services after handoff.
 * CFI code must install its own IDT before enabling interrupts.
 */

#endif

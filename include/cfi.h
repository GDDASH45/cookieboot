#ifndef COOKIEBIOS_CFI_H
#define COOKIEBIOS_CFI_H

/* CookieBoot CFI flat-binary handoff ABI. */
#define CFI_HANDOFF_MAGIC 0x31494643
#define CFI_LOAD_ADDRESS  0x00010000
#define CFI_STACK_TOP     0x00090000

#define CFI_CODE_SELECTOR 0x08
#define CFI_DATA_SELECTOR 0x10

/*
 * CFI application entry point:
 *
 *     void CFI_ENTRY cfi_main(void)
 *
 * The CFI startup stub calls cfi_main() using the 32-bit cdecl ABI.
 * When cfi_main() returns, the stub calls ExitBootServices() as a
 * terminal fallback. Applications should call ExitBootServices()
 * explicitly when their boot work is complete.
 */
#define CFI_ENTRY __attribute__((section(".text.cfi_main"), used))

#if defined(__GNUC__)
#define CFI_NORETURN __attribute__((noreturn))
#else
#define CFI_NORETURN
#endif

void cfi_main(void);
void ExitBootServices(void) CFI_NORETURN;

/*
 * CFI images are raw 32-bit x86 flat binaries, not ELF files.
 * Byte zero is the startup stub and is loaded at physical 0x10000.
 *
 * cfi_main() receives this inherited machine state:
 *   CPU mode:       32-bit protected mode
 *   CS:             0x08, flat 4 GiB code segment
 *   DS/ES/FS/GS/SS: 0x10, flat 4 GiB data segments
 *   ESP:            0x00090000 (16-byte aligned before C call)
 *   EAX:            CFI_HANDOFF_MAGIC ("CFI1")
 *   EBX:            BIOS boot drive number (e.g. 0x80)
 *   EFLAGS.IF:      0 (interrupts disabled)
 *   Paging:         disabled; linear addresses equal physical addresses
 *
 * ExitBootServices disables interrupts and halts the processor. The current
 * firmware has no persistent boot-services table to return to. CFI code must
 * install its own IDT before enabling interrupts.
 */

#endif

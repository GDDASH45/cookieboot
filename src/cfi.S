#include "cfi.h"

.code16
.section .text.cfi, "ax"
.global cfi_enter
.type cfi_enter, @function

/*
 * Enter a flat 32-bit protected-mode CFI image.
 *
 * C ABI input (GCC -m16): uint32_t bios_drive at 4(%esp).
 * This routine does not return.
 */
cfi_enter:
    cli
    cld

    /* Preserve the BIOS drive number across the mode switch. */
    movl 4(%esp), %ebx

    /* The GDTR and GDT live in initialized low RAM, with DS=0. */
    lgdt cfi_gdt_pointer

    /* Set CR0.PE, then perform a 32-bit far jump to reload CS. */
    movl %cr0, %eax
    orl $0x00000001, %eax
    movl %eax, %cr0

    .byte 0x66, 0xEA
    .long cfi_protected_entry
    .word CFI_CODE_SELECTOR

.code32
cfi_protected_entry:
    movw $CFI_DATA_SELECTOR, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss

    /* Flat, identity-mapped physical addressing; paging remains disabled. */
    movl $CFI_STACK_TOP, %esp
    xorl %ebp, %ebp

    /* CFI handoff ABI: EAX=magic, EBX=BIOS drive number. */
    movl $CFI_HANDOFF_MAGIC, %eax

    /* Entry is the first byte of the flat binary at physical 0x10000. */
    .byte 0xEA
    .long CFI_LOAD_ADDRESS
    .word CFI_CODE_SELECTOR

.size cfi_enter, .-cfi_enter

/*
 * This initialized data is copied from ROM into low RAM by bios_entry
 * before bios_main runs. Its physical address is therefore usable by
 * LGDT while the processor is still in real mode with DS=0.
 */
.section .data, "aw"
.align 8
cfi_gdt:
    .quad 0x0000000000000000
    .long 0x0000FFFF
    .long 0x00CF9A00
    .long 0x0000FFFF
    .long 0x00CF9200

cfi_gdt_pointer:
    .word (cfi_gdt_pointer_end - cfi_gdt - 1)
    .long cfi_gdt
cfi_gdt_pointer_end:

.section .note.GNU-stack,"",@progbits

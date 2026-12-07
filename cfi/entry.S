/*
 * CFI raw-binary startup.
 *
 * Linked at 0x10000; this must be the first code in the flat image.
 * BIOS handoff: EAX=CFI1, EBX=BIOS drive number.
 */
.code32
.section .text.entry, "ax"
.global _cfi_start
.type _cfi_start, @function
.extern cfi_main
.extern ExitBootServices
.extern __bss_start
.extern __bss_end

_cfi_start:
    cli
    cld

    /* Clear C globals before entering application code. */
    xorl %eax, %eax
    movl $__bss_start, %edi
    movl $__bss_end, %ecx
    subl %edi, %ecx
    rep stosb

    /* 32-bit SysV ABI: align ESP immediately before CALL. */
    andl $-16, %esp
    call cfi_main

    /* A returning cfi_main is treated as a completed boot operation. */
    call ExitBootServices

1:
    cli
    hlt
    jmp 1b
.size _cfi_start, .-_cfi_start

.section .note.GNU-stack,"",@progbits

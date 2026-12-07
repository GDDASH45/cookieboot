/*
 * CFI raw-binary startup.
 *
 * This is linked at 0x10000 and must be the first bytes in the image.
 * The BIOS handoff supplies EAX=CFI1 and EBX=the BIOS drive number.
 */
.code32
.section .text.entry, "ax"
.global _cfi_start
.type _cfi_start, @function
.extern cfi_main
.extern ExitBootServices

_cfi_start:
    cli
    cld

    /* Keep the handoff registers intact; align the cdecl stack. */
    andl $-16, %esp
    subl $12, %esp
    call cfi_main

    /* A returning cfi_main is treated as a completed boot operation. */
    call ExitBootServices

1:
    cli
    hlt
    jmp 1b
.size _cfi_start, .-_cfi_start

.section .note.GNU-stack,"",@progbits

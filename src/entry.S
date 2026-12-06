.code16

.section .text.entry, "ax"
.global bios_entry

bios_entry:
    cli
    cld

    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss

    movw $0x7000, %sp

    /*
     * Temporary halt until protected-mode
     * transition and C ABI are implemented.
     */

bios_halt:
    cli
    hlt
    jmp bios_halt


.section .reset_vector, "ax"
.global bios_reset

bios_reset:
    /*
     * F000:0000 = physical 0xF0000.
     * Entry must be linked at physical 0xF0000.
     */
    .byte 0xEA
    .word 0x0000
    .word 0xF000

    .fill 9, 1, 0x90


.section .note.GNU-stack,"",@progbits
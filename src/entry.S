.code16

.section .text.entry, "ax"
.global bios_entry
.extern bios_main

bios_entry:
    cli
    cld

    /*
     * Initialize real-mode data and stack segments.
     */
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss

    /*
     * GCC -m16 uses 32-bit stack operations.
     * Explicitly initialize all of ESP, not only SP.
     */
    movl $0x00007000, %esp

    /*
     * POST/debug marker: entry point reached.
     * QEMU can display this through I/O port 0xE9.
     */
    movw $0x00E9, %dx
    movb $'B', %al
    outb %al, %dx

    /*
     * Enter the freestanding C firmware core.
     */
    calll bios_main

bios_halt:
    cli
    hlt
    jmp bios_halt


.section .reset_vector, "ax"
.global bios_reset

bios_reset:
    /*
     * Reset vector at physical 0xFFFF0:
     * far jump to F000:0000 (physical 0xF0000).
     */
    .byte 0xEA
    .word 0x0000
    .word 0xF000
    .fill 11, 1, 0x90


.section .note.GNU-stack,"",@progbits

.code16

.section .text.entry, "ax"
.global bios_entry
.extern bios_main

bios_entry:
    cli
    cld

    /*
     * Initialize real-mode segments.
     */
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss

    /*
     * Initialize a 32-bit-compatible stack.
     * Stack is below the conventional BIOS data area.
     */
    movw $0x7000, %sp
    movl %esp, %eax
    andl $0xFFFF0000, %eax
    orl $0x00007000, %eax
    movl %eax, %esp

    movw $0x00E9, %dx
    movb $'B', %al
    outb %al, %dx

    /*
     * Call GCC -m16 C code.
     */
    calll bios_main

bios_halt:
    cli
    hlt
    jmp bios_halt


.section .reset_vector, "ax"
.global bios_reset

bios_reset:
    .byte 0xEA
    .word 0x0000
    .word 0xF000
    .fill 11, 1, 0x90


.section .note.GNU-stack,"",@progbits

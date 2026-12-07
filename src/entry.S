.code16

.section .text.entry, "ax"
.global bios_entry
.extern bios_main
.extern __rodata_rom_offset
.extern __rodata_start
.extern __rodata_size
.extern __data_rom_offset
.extern __data_start
.extern __data_size
.extern __bss_start
.extern __bss_size

bios_entry:
    cli
    cld

    /*
     * Copy .rodata and .data from the ROM image into low RAM.
     * Their VMA addresses must fit in 16-bit offsets with DS=0.
     */
    movw $0xF000, %ax
    movw %ax, %ds
    xorw %ax, %ax
    movw %ax, %es

    movw $__rodata_rom_offset, %si
    movw $__rodata_start, %di
    movw $__rodata_size, %cx
    rep movsb

    movw $0xF000, %ax
    movw %ax, %ds
    xorw %ax, %ax
    movw %ax, %es

    movw $__data_rom_offset, %si
    movw $__data_start, %di
    movw $__data_size, %cx
    rep movsb

    /*
     * Clear zero-initialized globals before entering C.
     */
    xorw %ax, %ax
    movw %ax, %es
    movw $__bss_start, %di
    movw $__bss_size, %cx
    rep stosb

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

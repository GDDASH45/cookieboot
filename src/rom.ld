OUTPUT_FORMAT("elf32-i386")
OUTPUT_ARCH(i386)
ENTRY(bios_reset)

MEMORY
{
    ROM (rx)  : ORIGIN = 0x000E0000, LENGTH = 128K
    RAM (rwx) : ORIGIN = 0x00000500, LENGTH = 0x7B00
}

SECTIONS
{
    . = ORIGIN(ROM);

    .text :
    {
        KEEP(*(.text.entry))
        *(.text .text.*)
    } > ROM

    .rodata :
    {
        *(.rodata .rodata.*)
    } > ROM

    .data :
    {
        *(.data .data.*)
    } > RAM AT> ROM

    .bss (NOLOAD) :
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        __bss_end = .;
    } > RAM

    . = 0x000FFFF0;

    .reset_vector :
    {
        KEEP(*(.reset_vector))
    } > ROM

    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}

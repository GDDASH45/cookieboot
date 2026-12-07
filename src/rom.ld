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
    .text 0x000F0000 :
    {
        KEEP(*(.text.entry))
        *(.text .text.*)
    } > ROM

    /*
     * Real-mode data references use 16-bit offsets with DS=0.
     * Keep constants in low RAM and copy their ROM image during entry.
     */
    .rodata :
    {
        __rodata_start = .;
        *(.rodata .rodata.*)
        __rodata_end = .;
    } > RAM AT> ROM
    __rodata_load = LOADADDR(.rodata);
    __rodata_rom_offset = LOADADDR(.rodata) - 0x000F0000;
    __rodata_size = SIZEOF(.rodata);

    .data :
    {
        __data_start = .;
        *(.data .data.*)
        __data_end = .;
    } > RAM AT> ROM
    __data_load = LOADADDR(.data);
    __data_rom_offset = LOADADDR(.data) - 0x000F0000;
    __data_size = SIZEOF(.data);

    .bss (NOLOAD) :
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        __bss_end = .;
    } > RAM
    __bss_size = SIZEOF(.bss);

    .reset_vector 0x000FFFF0 :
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

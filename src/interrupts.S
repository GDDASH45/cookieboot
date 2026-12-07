.code16

.section .text, "ax"

.global bios_interrupts_init
.type bios_interrupts_init, @function
.extern vga_init
.extern vga_clear
.extern vga_putchar

/*
 * Install the CookieBIOS INT 10h video service.
 * The firmware is linked at F000:0000, so the handler offset is
 * the low 16 bits of its linked physical address.
 */
bios_interrupts_init:
    pushw %ax
    pushw %es

    xorw %ax, %ax
    movw %ax, %es

    /*
     * Derive the handler's 16-bit offset at runtime. The assembler
     * cannot encode a ROM VMA (0xF0000+) into a 16-bit immediate.
     * The local CALL/POP obtains our current IP; the same-section
     * difference to int10_handler is a link-independent constant.
     */
    callw .Lint10_get_ip
.Lint10_get_ip:
    popw %ax
    addw $(int10_handler - .Lint10_get_ip), %ax
    movw %ax, %es:0x0040

    /* The reset entry executes with CS=F000h. */
    pushw %cs
    popw %ax
    movw %ax, %es:0x0042

    popw %es
    popw %ax
    retl

/*
 * INT 10h register frame on entry:
 *   AH = function
 *   AL = function argument / character
 *   BL = text attribute for teletype output
 *
 * Supported:
 *   AH=00h, AL=03h  Set 80x25 color text mode
 *   AH=0Eh          Teletype output
 *
 * Unsupported functions return AH=86h.
 */
int10_handler:
    cld
    pushal
    pushw %ds
    pushw %es
    pushw %fs
    pushw %gs

    /*
     * C globals are linked into low RAM with DS=0.
     * Do not use CS as the C data segment.
     */
    xorw %ax, %ax
    movw %ax, %ds

    cmpb $0x00, 37(%esp)
    je .Lint10_set_mode

    cmpb $0x0E, 37(%esp)
    je .Lint10_teletype

.Lint10_unsupported:
    movb $0x86, 37(%esp)
    jmp .Lint10_done

.Lint10_set_mode:
    cmpb $0x03, 36(%esp)
    jne .Lint10_unsupported

    calll vga_init
    pushl $0x07
    calll vga_clear
    addl $4, %esp
    jmp .Lint10_done

.Lint10_teletype:
    movzbl 36(%esp), %eax
    pushl $0x0F
    pushl %eax
    calll vga_putchar
    addl $8, %esp

.Lint10_done:
    popw %gs
    popw %fs
    popw %es
    popw %ds
    popal
    iret

.section .note.GNU-stack, "", @progbits

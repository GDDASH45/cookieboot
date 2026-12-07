/*
 * Terminal CFI ExitBootServices implementation.
 *
 * This firmware currently exposes no persistent BIOS boot-services table.
 * ExitBootServices therefore marks the end of firmware execution and halts.
 * A future OS handoff API can replace this implementation.
 */
.code32
.section .text.runtime, "ax"
.global ExitBootServices
.type ExitBootServices, @function

ExitBootServices:
    cli
1:
    hlt
    jmp 1b

.size ExitBootServices, .-ExitBootServices

.section .note.GNU-stack,"",@progbits

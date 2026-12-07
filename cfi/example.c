#include "cfi.h"

void CFI_ENTRY cfi_main(void)
{
    /*
     * Put the CFI application's boot logic here.
     * Install an IDT before enabling interrupts.
     */

    ExitBootServices();
}

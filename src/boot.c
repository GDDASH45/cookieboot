#include <stdint.h>
#include "boot.h"
#include "io.h"
#include "vga.h"

#define ATA_PRIMARY_IO   0x1F0
#define ATA_SECONDARY_IO 0x170
#define ATA_PRIMARY_CTRL 0x3F6
#define ATA_SECONDARY_CTRL 0x376

#define ATA_REG_DATA      0
#define ATA_REG_ERROR     1
#define ATA_REG_SECCOUNT  2
#define ATA_REG_LBA0      3
#define ATA_REG_LBA1      4
#define ATA_REG_LBA2      5
#define ATA_REG_DRIVE     6
#define ATA_REG_STATUS    7
#define ATA_REG_COMMAND   7

#define ATA_CMD_IDENTIFY        0xEC
#define ATA_CMD_IDENTIFY_PACKET 0xA1
#define ATA_CMD_READ_SECTORS    0x20

#define ATA_STATUS_ERR  0x01
#define ATA_STATUS_DRQ  0x08
#define ATA_STATUS_BSY  0x80

#define BOOT_DEVICE_ATA  1
#define BOOT_DEVICE_ATAPI 2

struct boot_device {
    uint16_t io;
    uint16_t control;
    uint8_t drive;
    uint8_t bios_drive;
    uint8_t type;
    const char *name;
};

static struct boot_device devices[4];
static uint8_t device_count;

static void ata_delay(uint16_t control)
{
    (void)inb(control);
    (void)inb(control);
    (void)inb(control);
    (void)inb(control);
}

static int ata_wait(uint16_t io, uint8_t mask, uint8_t value)
{
    for (uint32_t timeout = 0; timeout < 1000000UL; timeout++)
    {
        uint8_t status = inb(io + ATA_REG_STATUS);

        if (status == 0x00 || status == 0xFF)
            return 0;

        if (!(status & ATA_STATUS_BSY)
            && (status & mask) == value)
            return 1;
    }

    return 0;
}

static int ata_probe(uint16_t io, uint16_t control,
                     uint8_t drive, uint8_t bios_drive, const char *name)
{
    outb(io + ATA_REG_DRIVE, (uint8_t)(0xA0 | (drive << 4)));
    ata_delay(control);

    outb(io + ATA_REG_SECCOUNT, 0);
    outb(io + ATA_REG_LBA0, 0);
    outb(io + ATA_REG_LBA1, 0);
    outb(io + ATA_REG_LBA2, 0);
    outb(io + ATA_REG_COMMAND, ATA_CMD_IDENTIFY);

    uint8_t status = inb(io + ATA_REG_STATUS);
    if (status == 0 || status == 0xFF)
        return 0;

    if (!ata_wait(io, ATA_STATUS_BSY, 0))
    {
        /* Some ATAPI devices report their type signature after BSY clears. */
        status = inb(io + ATA_REG_STATUS);
        if (status == 0 || status == 0xFF)
            return 0;
    }

    uint8_t lba_mid = inb(io + ATA_REG_LBA1);
    uint8_t lba_high = inb(io + ATA_REG_LBA2);
    uint8_t type = 0;

    if (lba_mid == 0x14 && lba_high == 0xEB)
        type = BOOT_DEVICE_ATAPI;
    else if (lba_mid == 0x69 && lba_high == 0x96)
        type = BOOT_DEVICE_ATAPI;
    else if (ata_wait(io, ATA_STATUS_DRQ, ATA_STATUS_DRQ))
        type = BOOT_DEVICE_ATA;
    else
        return 0;

    if (type == BOOT_DEVICE_ATA)
    {
        /* Drain IDENTIFY DEVICE data. */
        for (uint16_t i = 0; i < 256; i++)
            (void)inw(io + ATA_REG_DATA);
    }

    struct boot_device *device = &devices[device_count++];
    device->io = io;
    device->control = control;
    device->drive = drive;
    device->bios_drive = bios_drive;
    device->type = type;
    device->name = name;
    return 1;
}

static void discover_boot_devices(void)
{
    device_count = 0;

    ata_probe(ATA_PRIMARY_IO, ATA_PRIMARY_CTRL, 0, 0x80, "Primary Master");
    ata_probe(ATA_PRIMARY_IO, ATA_PRIMARY_CTRL, 1, 0x81, "Primary Slave");
    ata_probe(ATA_SECONDARY_IO, ATA_SECONDARY_CTRL, 0, 0x82, "Secondary Master");
    ata_probe(ATA_SECONDARY_IO, ATA_SECONDARY_CTRL, 1, 0x83, "Secondary Slave");
}

static int ata_read_boot_sector(const struct boot_device *device)
{
    uint16_t io = device->io;

    outb(io + ATA_REG_DRIVE, (uint8_t)(0xE0 | (device->drive << 4)));
    ata_delay(device->control);

    outb(io + ATA_REG_SECCOUNT, 1);
    outb(io + ATA_REG_LBA0, 0);
    outb(io + ATA_REG_LBA1, 0);
    outb(io + ATA_REG_LBA2, 0);
    outb(io + ATA_REG_COMMAND, ATA_CMD_READ_SECTORS);

    if (!ata_wait(io, ATA_STATUS_DRQ, ATA_STATUS_DRQ))
        return 0;

    __asm__ volatile (
        "xorw %%ax, %%ax\n"
        "movw %%ax, %%es\n"
        "movw $0x7C00, %%di\n"
        "movw $256, %%cx\n"
        "cld\n"
        "rep insw"
        :
        : "d"(io + ATA_REG_DATA)
        : "eax", "ecx", "edi", "memory", "cc"
    );

    if (inb(io + ATA_REG_STATUS) & ATA_STATUS_ERR)
        return 0;

    return *(volatile uint16_t *)0x7DFE == 0xAA55;
}

static void boot_selected(const struct boot_device *device)
{
    if (device->type != BOOT_DEVICE_ATA)
    {
        vga_print("\nThis device is detected, but ATAPI boot is not implemented yet.\n",
                  VGA_COLOR_YELLOW);
        return;
    }

    vga_print("\nReading boot sector...\n", VGA_COLOR_WHITE);

    if (!ata_read_boot_sector(device))
    {
        vga_print("Boot failed: no valid boot sector or disk read error.\n",
                  VGA_COLOR_RED);
        return;
    }

    vga_print("Starting boot sector...\n", VGA_COLOR_GREEN);

    __asm__ volatile (
        "cli\n"
        "xorw %%ax, %%ax\n"
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%ss\n"
        "movw $0x7C00, %%sp\n"
        "movb %b0, %%dl\n"
        "ljmp $0x0000, $0x7C00"
        :
        : "b"(device->bios_drive)
        : "eax", "edx", "memory"
    );

    for (;;)
        __asm__ volatile ("cli; hlt");
}

static int keyboard_wait_input_empty(void)
{
    for (uint32_t timeout = 0; timeout < 100000UL; timeout++)
    {
        if (!(inb(0x64) & 0x02))
            return 1;
    }

    return 0;
}

static int keyboard_wait_output_full(void)
{
    for (uint32_t timeout = 0; timeout < 100000UL; timeout++)
    {
        if (inb(0x64) & 0x01)
            return 1;
    }

    return 0;
}

static int keyboard_send(uint8_t value)
{
    if (!keyboard_wait_input_empty())
        return 0;

    outb(0x60, value);

    if (!keyboard_wait_output_full())
        return 0;

    return inb(0x60) == 0xFA;
}

static void keyboard_init(void)
{
    /* Drain stale controller output before enabling the first PS/2 port. */
    for (uint8_t i = 0; i < 16 && (inb(0x64) & 0x01); i++)
        (void)inb(0x60);

    if (keyboard_wait_input_empty())
    {
        outb(0x64, 0xAE); /* Enable first PS/2 port. */
        (void)keyboard_wait_input_empty();
    }

    /* F4 asks the keyboard to begin sending scan codes. */
    (void)keyboard_send(0xF4);
}

static uint8_t keyboard_read(void)
{
    while (!(inb(0x64) & 0x01))
        ;

    return inb(0x60);
}

static void draw_menu(uint8_t selected)
{
    vga_clear(VGA_COLOR_BLACK);
    vga_print("CookieBIOS - Boot Manager\n", VGA_COLOR_YELLOW);
    vga_print("----------------------------------------\n", VGA_COLOR_WHITE);
    vga_print("Boot devices discovered during POST:\n\n", VGA_COLOR_WHITE);

    if (!device_count)
    {
        vga_print("No supported IDE devices found.\n", VGA_COLOR_RED);
    }
    else
    {
        for (uint8_t i = 0; i < device_count; i++)
        {
            vga_print(i == selected ? " > " : "   ",
                      i == selected ? VGA_COLOR_GREEN : VGA_COLOR_WHITE);
            vga_print(devices[i].name,
                      i == selected ? VGA_COLOR_GREEN : VGA_COLOR_WHITE);

            if (devices[i].type == BOOT_DEVICE_ATA)
                vga_print("  [ATA disk]\n", VGA_COLOR_WHITE);
            else
                vga_print("  [ATAPI device - boot pending]\n",
                          VGA_COLOR_YELLOW);
        }
    }

    vga_print("\nUse UP/DOWN to select, ENTER to boot.\n",
              VGA_COLOR_WHITE);
    vga_print("Detected devices are listed in discovery order.\n",
              VGA_COLOR_WHITE);
}

void boot_menu(void)
{
    uint8_t selected = 0;
    uint8_t key;
    uint8_t extended = 0;
    uint8_t set2_break = 0;

    keyboard_init();
    discover_boot_devices();
    draw_menu(selected);

    for (;;)
    {
        key = keyboard_read();

        /*
         * Support both translated Set 1 and native Set 2 scan codes.
         * With controller translation enabled, arrows are E0 48/E0 50.
         * Without translation, they are E0 75/E0 72 and releases use F0.
         */
        if (key == 0xE0)
        {
            extended = 1;
            continue;
        }

        if (key == 0xE1)
        {
            extended = 0;
            set2_break = 0;
            continue;
        }

        if (key == 0xF0)
        {
            set2_break = 1;
            continue;
        }

        /* Set 1 break codes have bit 7 set; Set 2 uses the F0 prefix. */
        if ((key & 0x80) || set2_break)
        {
            extended = 0;
            set2_break = 0;
            continue;
        }

        uint8_t action = 0;

        if (extended)
        {
            if (key == 0x48 || key == 0x75)
                action = 1; /* Up */
            else if (key == 0x50 || key == 0x72)
                action = 2; /* Down */
        }
        else if (key == 0x1C || key == 0x5A)
        {
            action = 3; /* Enter */
        }

        extended = 0;
        set2_break = 0;

        if (action == 1 && device_count)
        {
            selected = selected ? (uint8_t)(selected - 1)
                                : (uint8_t)(device_count - 1);
            draw_menu(selected);
        }
        else if (action == 2 && device_count)
        {
            selected = (uint8_t)((selected + 1) % device_count);
            draw_menu(selected);
        }
        else if (action == 3 && device_count)
        {
            boot_selected(&devices[selected]);
            draw_menu(selected);
        }
    }
}

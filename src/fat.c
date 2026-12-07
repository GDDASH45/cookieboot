#include <stdint.h>
#include "fat.h"
#include "io.h"
#include "vga.h"

#define ATA_DATA       0
#define ATA_SECCOUNT   2
#define ATA_LBA0       3
#define ATA_LBA1       4
#define ATA_LBA2       5
#define ATA_DRIVE      6
#define ATA_STATUS     7
#define ATA_COMMAND    7
#define ATA_READ       0x20

#define ATA_BSY 0x80
#define ATA_DRQ 0x08
#define ATA_ERR 0x01

#define FAT12 12
#define FAT16 16
#define FAT32 32
#define CFI_LOAD_SEG 0x1000
#define CFI_MAX_SIZE 0x70000UL
#define FAT_EOC 0x0FFFFFF8UL

struct fat_volume {
    uint32_t partition_lba;
    uint32_t total_sectors;
    uint32_t fat_lba;
    uint32_t fat_sectors;
    uint32_t root_lba;
    uint32_t root_sectors;
    uint32_t data_lba;
    uint32_t root_cluster;
    uint32_t cluster_count;
    uint16_t bytes_per_sector;
    uint16_t root_entries;
    uint8_t sectors_per_cluster;
    uint8_t fat_count;
    uint8_t type;
};

struct fat_file {
    uint32_t first_cluster;
    uint32_t size;
};

static uint8_t sector_buffer[512];
static uint32_t cached_fat_sector = 0xFFFFFFFFUL;

static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void ata_delay(uint16_t control)
{
    (void)inb(control);
    (void)inb(control);
    (void)inb(control);
    (void)inb(control);
}

static int ata_wait(uint16_t io, uint8_t mask, uint8_t expected)
{
    uint32_t timeout;

    for (timeout = 0; timeout < 1000000UL; timeout++)
    {
        uint8_t status = inb(io + ATA_STATUS);

        if (status == 0 || status == 0xFF)
            return 0;
        if (!(status & ATA_BSY) && (status & mask) == expected)
            return 1;
        if (!(status & ATA_BSY) && (status & ATA_ERR))
            return 0;
    }

    return 0;
}

/* Read one LBA28 sector into the low-memory sector buffer. */
static int disk_read(uint16_t io, uint16_t control,
                     uint8_t drive, uint32_t lba)
{
    cached_fat_sector = 0xFFFFFFFFUL;
    uint16_t destination = (uint16_t)(uintptr_t)sector_buffer;

    if (lba > 0x0FFFFFFFUL)
        return 0;

    outb(io + ATA_DRIVE, (uint8_t)(0xE0 | (drive << 4)
                                  | ((lba >> 24) & 0x0F)));
    ata_delay(control);
    outb(io + ATA_SECCOUNT, 1);
    outb(io + ATA_LBA0, (uint8_t)lba);
    outb(io + ATA_LBA1, (uint8_t)(lba >> 8));
    outb(io + ATA_LBA2, (uint8_t)(lba >> 16));
    outb(io + ATA_COMMAND, ATA_READ);

    if (!ata_wait(io, ATA_DRQ, ATA_DRQ))
        return 0;

    __asm__ volatile (
        "pushw %%es\n"
        "movw %%ds, %%ax\n"
        "movw %%ax, %%es\n"
        "movw %1, %%di\n"
        "movw $256, %%cx\n"
        "cld\n"
        "rep insw\n"
        "popw %%es"
        :
        : "d"(io + ATA_DATA), "m"(destination)
        : "eax", "ecx", "edi", "memory", "cc"
    );

    return !(inb(io + ATA_STATUS) & ATA_ERR);
}

/* Read one sector directly to the next 512-byte slot at ES:0000. */
static int disk_read_to_load(uint16_t io, uint16_t control,
                             uint8_t drive, uint32_t lba,
                             uint16_t load_segment)
{
    cached_fat_sector = 0xFFFFFFFFUL;
    if (lba > 0x0FFFFFFFUL)
        return 0;

    outb(io + ATA_DRIVE, (uint8_t)(0xE0 | (drive << 4)
                                  | ((lba >> 24) & 0x0F)));
    ata_delay(control);
    outb(io + ATA_SECCOUNT, 1);
    outb(io + ATA_LBA0, (uint8_t)lba);
    outb(io + ATA_LBA1, (uint8_t)(lba >> 8));
    outb(io + ATA_LBA2, (uint8_t)(lba >> 16));
    outb(io + ATA_COMMAND, ATA_READ);

    if (!ata_wait(io, ATA_DRQ, ATA_DRQ))
        return 0;

    __asm__ volatile (
        "pushw %%es\n"
        "movw %1, %%es\n"
        "xorw %%di, %%di\n"
        "movw $256, %%cx\n"
        "cld\n"
        "rep insw\n"
        "popw %%es"
        :
        : "d"(io + ATA_DATA), "m"(load_segment)
        : "ecx", "edi", "memory", "cc"
    );

    return !(inb(io + ATA_STATUS) & ATA_ERR);
}

static int valid_bpb(const uint8_t *b, struct fat_volume *v,
                     uint32_t partition_lba)
{
    uint32_t total, fat_size, data_sectors;

    if (read16(b + 11) != 512 || b[13] == 0
        || (b[13] & (b[13] - 1)) != 0
        || read16(b + 14) == 0 || b[16] == 0)
        return 0;

    total = read16(b + 19);
    if (!total)
        total = read32(b + 32);

    fat_size = read16(b + 22);
    if (!fat_size)
        fat_size = read32(b + 36);

    if (!total || !fat_size)
        return 0;

    v->partition_lba = partition_lba;
    v->total_sectors = total;
    v->bytes_per_sector = 512;
    v->sectors_per_cluster = b[13];
    v->fat_count = b[16];
    v->root_entries = read16(b + 17);
    v->fat_lba = partition_lba + read16(b + 14);
    v->fat_sectors = fat_size;
    v->root_sectors = ((uint32_t)v->root_entries * 32 + 511) / 512;
    v->root_lba = v->fat_lba + (uint32_t)v->fat_count * fat_size;
    v->data_lba = v->root_lba + v->root_sectors;

    if (v->data_lba < partition_lba
        || v->data_lba - partition_lba >= total)
        return 0;

    data_sectors = total - (v->data_lba - partition_lba);
    v->cluster_count = data_sectors / v->sectors_per_cluster;

    if (v->cluster_count < 4085)
        v->type = FAT12;
    else if (v->cluster_count < 65525)
        v->type = FAT16;
    else
        v->type = FAT32;

    if (v->type == FAT32)
    {
        if (read16(b + 22) != 0)
            return 0;
        v->root_cluster = read32(b + 44) & 0x0FFFFFFFUL;
        v->fat_lba = partition_lba + read16(b + 14);
        v->fat_sectors = read32(b + 36);
        v->root_lba = 0;
        v->root_sectors = 0;
    }
    else
    {
        v->root_cluster = 0;
    }

    return v->root_cluster < v->cluster_count + 2;
}

static int mount_volume(uint16_t io, uint16_t control, uint8_t drive,
                        struct fat_volume *v)
{
    uint8_t i;

    if (disk_read(io, control, drive, 0))
    {
        if (valid_bpb(sector_buffer, v, 0))
            return 1;

        /* Otherwise interpret sector zero as an MBR partition table. */
        if (read16(sector_buffer + 510) == 0xAA55)
        {
            uint32_t starts[4];

            /* Preserve all partition LBAs before reusing sector_buffer. */
            for (i = 0; i < 4; i++)
                starts[i] = read32(sector_buffer + 446
                                   + (uint16_t)i * 16 + 8);

            for (i = 0; i < 4; i++)
            {
                if (!starts[i])
                    continue;

                if (!disk_read(io, control, drive, starts[i]))
                    continue;

                if (valid_bpb(sector_buffer, v, starts[i]))
                    return 1;
            }
        }
    }

    return 0;
}

static uint32_t cluster_lba(const struct fat_volume *v, uint32_t cluster)
{
    return v->data_lba
         + (cluster - 2) * v->sectors_per_cluster;
}

static int fat_read_byte(uint16_t io, uint16_t control, uint8_t drive,
                         const struct fat_volume *v, uint32_t offset,
                         uint8_t *value)
{
    uint32_t lba = v->fat_lba + offset / 512;

    if (lba >= v->fat_lba + v->fat_sectors)
        return 0;

    if (cached_fat_sector != lba)
    {
        if (!disk_read(io, control, drive, lba))
            return 0;
        cached_fat_sector = lba;
    }

    *value = sector_buffer[offset % 512];
    return 1;
}

static int next_cluster(uint16_t io, uint16_t control, uint8_t drive,
                        const struct fat_volume *v, uint32_t cluster,
                        uint32_t *next)
{
    uint32_t offset;
    uint8_t a, b, c;

    if (v->type == FAT12)
    {
        offset = cluster + cluster / 2;
        if (!fat_read_byte(io, control, drive, v, offset, &a)
            || !fat_read_byte(io, control, drive, v, offset + 1, &b))
            return 0;
        *next = (cluster & 1) ? (((uint32_t)b << 4) | (a >> 4))
                              : (((uint32_t)b << 8) | a);
        *next &= 0x0FFF;
        return 1;
    }

    if (v->type == FAT16)
    {
        offset = cluster * 2;
        if (!fat_read_byte(io, control, drive, v, offset, &a)
            || !fat_read_byte(io, control, drive, v, offset + 1, &b))
            return 0;
        *next = (uint32_t)a | ((uint32_t)b << 8);
        return 1;
    }

    offset = cluster * 4;
    if (!fat_read_byte(io, control, drive, v, offset, &a)
        || !fat_read_byte(io, control, drive, v, offset + 1, &b)
        || !fat_read_byte(io, control, drive, v, offset + 2, &c))
        return 0;
    {
        uint8_t d;
        if (!fat_read_byte(io, control, drive, v, offset + 3, &d))
            return 0;
        *next = ((uint32_t)d << 24) | ((uint32_t)c << 16)
              | ((uint32_t)b << 8) | a;
        *next &= 0x0FFFFFFFUL;
    }

    return 1;
}

static int is_eoc(const struct fat_volume *v, uint32_t cluster)
{
    if (v->type == FAT12) return cluster >= 0x0FF8UL;
    if (v->type == FAT16) return cluster >= 0xFFF8UL;
    return cluster >= 0x0FFFFFF8UL;
}

static int is_bad_cluster(const struct fat_volume *v, uint32_t cluster)
{
    if (v->type == FAT12) return cluster == 0x0FF7UL;
    if (v->type == FAT16) return cluster == 0xFFF7UL;
    return cluster == 0x0FFFFFF7UL;
}

static int find_in_cluster_dir(uint16_t io, uint16_t control, uint8_t drive,
                               const struct fat_volume *v, uint32_t first,
                               const char *name, uint32_t *found_cluster,
                               uint32_t *found_size)
{
    uint32_t cluster = first;
    uint32_t steps = 0;

    while (cluster >= 2 && cluster < v->cluster_count + 2
           && steps++ <= v->cluster_count)
    {
        uint8_t s;

        for (s = 0; s < v->sectors_per_cluster; s++)
        {
            uint32_t lba = cluster_lba(v, cluster) + s;
            uint16_t off;

            if (!disk_read(io, control, drive, lba))
                return 0;

            for (off = 0; off < 512; off += 32)
            {
                const uint8_t *e = sector_buffer + off;
                uint8_t attr = e[11];

                if (e[0] == 0x00)
                    return 0;
                if (e[0] == 0xE5 || attr == 0x0F || (attr & 0x08))
                    continue;
                if (name[8] == ' ' && !(attr & 0x10))
                    continue;
                if (name[8] == 'C' && (attr & 0x10))
                    continue;

                {
                    uint8_t j;
                    int equal = 1;
                    for (j = 0; j < 11; j++)
                    {
                        char c = name[j];
                        if (c >= 'a' && c <= 'z')
                            c = (char)(c - 'a' + 'A');
                        if ((uint8_t)c != e[j])
                        {
                            equal = 0;
                            break;
                        }
                    }

                    if (equal)
                    {
                        *found_cluster = ((uint32_t)read16(e + 20) << 16)
                                       | read16(e + 26);
                        *found_size = read32(e + 28);
                        return 1;
                    }
                }
            }
        }

        if (!next_cluster(io, control, drive, v, cluster, &cluster))
            return 0;
        if (is_eoc(v, cluster) || cluster == 0x0FFFFFF7UL)
            return 0;
    }

    return 0;
}

static int find_in_fixed_root(uint16_t io, uint16_t control, uint8_t drive,
                              const struct fat_volume *v, const char *name,
                              uint32_t *found_cluster,
                              uint32_t *found_size)
{
    uint32_t s;

    for (s = 0; s < v->root_sectors; s++)
    {
        uint16_t off;

        if (!disk_read(io, control, drive, v->root_lba + s))
            return 0;

        for (off = 0; off < 512; off += 32)
        {
            const uint8_t *e = sector_buffer + off;
            uint8_t j;
            int equal = 1;

            if (e[0] == 0x00)
                return 0;
            if (e[0] == 0xE5 || e[11] == 0x0F || (e[11] & 0x08))
                continue;
            if (name[8] == ' ' && !(e[11] & 0x10))
                continue;

            for (j = 0; j < 11; j++)
            {
                char c = name[j];
                if (c >= 'a' && c <= 'z')
                    c = (char)(c - 'a' + 'A');
                if ((uint8_t)c != e[j])
                {
                    equal = 0;
                    break;
                }
            }

            if (equal)
            {
                *found_cluster = read16(e + 26);
                *found_size = read32(e + 28);
                return 1;
            }
        }
    }

    return 0;
}

static int find_root_entry(uint16_t io, uint16_t control, uint8_t drive,
                           const struct fat_volume *v, const char *name,
                           uint32_t *cluster, uint32_t *size)
{
    if (v->type == FAT32)
        return find_in_cluster_dir(io, control, drive, v,
                                   v->root_cluster, name, cluster, size);

    return find_in_fixed_root(io, control, drive, v, name, cluster, size);
}

static int load_file(uint16_t io, uint16_t control, uint8_t drive,
                     const struct fat_volume *v, const struct fat_file *file)
{
    uint32_t cluster = file->first_cluster;
    uint32_t remaining = file->size;
    uint32_t steps = 0;
    uint16_t load_segment = CFI_LOAD_SEG;

    if (!file->size || file->size > CFI_MAX_SIZE || cluster < 2)
        return 0;

    while (remaining && cluster >= 2
           && cluster < v->cluster_count + 2
           && steps++ <= v->cluster_count)
    {
        uint8_t s;

        for (s = 0; s < v->sectors_per_cluster && remaining; s++)
        {
            if (!disk_read_to_load(io, control, drive,
                                   cluster_lba(v, cluster) + s,
                                   load_segment))
                return 0;

            load_segment = (uint16_t)(load_segment + 0x20);
            if (remaining > 512)
                remaining -= 512;
            else
                remaining = 0;
        }

        if (remaining)
        {
            if (!next_cluster(io, control, drive, v, cluster, &cluster))
                return 0;
            if (is_eoc(v, cluster) || is_bad_cluster(v, cluster))
                return 0;
        }
    }

    return remaining == 0;
}

int fat_boot_cfi(uint16_t io, uint16_t control,
                 uint8_t drive, uint8_t bios_drive)
{
    struct fat_volume volume;
    struct fat_file boot_dir;
    struct fat_file cfi_file;
    uint32_t cluster, size;

    cached_fat_sector = 0xFFFFFFFFUL;

    if (!mount_volume(io, control, drive, &volume))
    {
        vga_print("No supported FAT volume found.\n", VGA_COLOR_RED);
        return 0;
    }

    if (!find_root_entry(io, control, drive, &volume,
                         "BOOT       ", &cluster, &size))
    {
        vga_print("FAT volume has no \\BOOT directory.\n", VGA_COLOR_RED);
        return 0;
    }

    if (cluster < 2)
    {
        vga_print("Invalid BOOT directory cluster.\n", VGA_COLOR_RED);
        return 0;
    }

    boot_dir.first_cluster = cluster;
    boot_dir.size = size;

    if (!find_in_cluster_dir(io, control, drive, &volume,
                             boot_dir.first_cluster, "BOOT    CFI",
                             &cfi_file.first_cluster, &cfi_file.size))
    {
        vga_print("FAT volume has no \\BOOT\\BOOT.CFI file.\n",
                  VGA_COLOR_RED);
        return 0;
    }

    vga_print("Loading \\BOOT\\BOOT.CFI at 1000:0000...\n",
              VGA_COLOR_WHITE);

    if (!load_file(io, control, drive, &volume, &cfi_file))
    {
        vga_print("CFI file load failed or file is too large.\n",
                  VGA_COLOR_RED);
        return 0;
    }

    vga_print("Starting CFI bootloader...\n", VGA_COLOR_GREEN);

    __asm__ volatile (
        "cli\n"
        "cld\n"
        "xorw %%ax, %%ax\n"
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%ss\n"
        "movw $0x7000, %%sp\n"
        "movb %b0, %%dl\n"
        "ljmp $0x1000, $0x0000"
        :
        : "b"(bios_drive)
        : "eax", "edx", "memory"
    );

    for (;;)
        __asm__ volatile ("cli; hlt");

    return 1;
}

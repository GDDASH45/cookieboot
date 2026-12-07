CC      := gcc
LD      := ld
OBJCOPY := objcopy

BUILD   := build
INCLUDE := ../include
CFLAGS  := -m32 -ffreestanding -fno-pic -fno-pie -fno-stack-protector \
           -fno-builtin -fno-asynchronous-unwind-tables -mno-sse -mno-mmx \
           -Wall -Wextra -O2 -MMD -MP -I$(INCLUDE)
ASFLAGS := --32
LDFLAGS := -m elf_i386 -nostdlib -T link.ld

CFILES  := $(wildcard *.c)
COBJS   := $(patsubst %.c,$(BUILD)/%.o,$(CFILES))
OBJS    := $(BUILD)/entry.o $(BUILD)/runtime.o $(COBJS)

.PHONY: all
all: $(BUILD)/cfi.elf $(BUILD)/BOOT.CFI

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/entry.o: entry.S | $(BUILD)
	$(CC) -E -x assembler-with-cpp -I$(INCLUDE) $< -o $(BUILD)/entry.s
	$(AS) $(ASFLAGS) $(BUILD)/entry.s -o $@

$(BUILD)/runtime.o: runtime.S | $(BUILD)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/cfi.elf: $(OBJS) link.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(BUILD)/BOOT.CFI: $(BUILD)/cfi.elf
	$(OBJCOPY) -O binary $< $@

-include $(COBJS:.o=.d)

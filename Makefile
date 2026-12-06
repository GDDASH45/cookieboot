CC       := gcc
AS       := as
LD       := ld
OBJCOPY  := objcopy

BUILD    := build
SRC      := src
INCLUDE  := include

CFLAGS   := -m16 -ffreestanding -fno-pic -fno-pie \
            -fno-stack-protector -fno-builtin \
            -fno-asynchronous-unwind-tables \
            -mno-sse -mno-mmx -Wall -Wextra \
            -O2 -I$(INCLUDE)

ASFLAGS  := --32
LDFLAGS  := -m elf_i386 -nostdlib

CFILES   := $(wildcard $(SRC)/*.c)
SFILES   := $(wildcard $(SRC)/*.s)
SFILES  += $(wildcard $(SRC)/*.S)

COBJS    := $(patsubst $(SRC)/%.c,$(BUILD)/%.o,$(CFILES))
SOBJS    := $(patsubst $(SRC)/%.s,$(BUILD)/%.o,$(filter $(SRC)/%.s,$(SFILES)))
SOBJS   += $(patsubst $(SRC)/%.S,$(BUILD)/%.o,$(filter $(SRC)/%.S,$(SFILES)))

OBJS     := $(COBJS) $(SOBJS)

TARGET   := $(BUILD)/cookiebios.elf

.PHONY: all clean info rom

all: $(TARGET)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: $(SRC)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SRC)/%.s | $(BUILD)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/%.o: $(SRC)/%.S | $(BUILD)
	$(CC) -E -x assembler-with-cpp $< -o $(BUILD)/$*.s
	$(AS) $(ASFLAGS) $(BUILD)/$*.s -o $@

$(TARGET): $(OBJS) src/rom.ld
	$(LD) $(LDFLAGS) -T src/rom.ld -o $@ $(OBJS)

clean:
	rm -rf $(BUILD)

ROM := $(BUILD)/cookiebios.bin

$(ROM): $(TARGET)
	$(OBJCOPY) -O binary $< $@
	truncate -s 131072 $@

rom: $(ROM)

info:
	@echo "CookieBIOS build configuration"
	@echo "C compiler: $(CC)"
	@echo "Assembler:  $(AS)"
	@echo "Linker:     $(LD)"
	@echo "C sources:  $(CFILES)"
	@echo "ASM files:  $(SFILES)"
	@echo "Objects:    $(OBJS)"
	@echo "Target:     $(TARGET)"

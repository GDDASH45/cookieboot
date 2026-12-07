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
            -O2 -I$(INCLUDE) -MMD -MP

ASFLAGS  := --32
LDFLAGS  := -m elf_i386 -nostdlib

CFILES   := $(wildcard $(SRC)/*.c)
SFILES   := $(wildcard $(SRC)/*.s) $(wildcard $(SRC)/*.S)

COBJS    := $(patsubst $(SRC)/%.c,$(BUILD)/%.o,$(CFILES))
SOBJS    := $(patsubst $(SRC)/%.s,$(BUILD)/%.o,$(filter $(SRC)/%.s,$(SFILES)))
SOBJS   += $(patsubst $(SRC)/%.S,$(BUILD)/%.o,$(filter $(SRC)/%.S,$(SFILES)))

OBJS     := $(COBJS) $(SOBJS)
DEPS     := $(COBJS:.o=.d)

TARGET   := $(BUILD)/cookiebios.elf
ROM      := $(BUILD)/cookiebios.bin
ROM_SIZE := 131072

.PHONY: all clean info rom

all: rom

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: $(SRC)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SRC)/%.s | $(BUILD)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/%.o: $(SRC)/%.S | $(BUILD)
	$(CC) -E -x assembler-with-cpp -I$(INCLUDE) $< -o $(BUILD)/$*.s
	$(AS) $(ASFLAGS) $(BUILD)/$*.s -o $@

$(TARGET): $(OBJS) $(SRC)/rom.ld
	$(LD) $(LDFLAGS) -T $(SRC)/rom.ld -o $@ $(OBJS)

$(ROM): $(TARGET)
	$(OBJCOPY) -O binary $< $(BUILD)/cookiebios-part.bin
	printf '%65536s' | tr ' ' '\377' > $@
	cat $(BUILD)/cookiebios-part.bin >> $@
	truncate -s $(ROM_SIZE) $@

rom: $(ROM)

clean:
	rm -rf $(BUILD)

info:
	@echo "CookieBIOS build configuration"
	@echo "C compiler: $(CC)"
	@echo "Assembler:  $(AS)"
	@echo "Linker:     $(LD)"
	@echo "C sources:  $(CFILES)"
	@echo "ASM files:  $(SFILES)"
	@echo "Objects:    $(OBJS)"
	@echo "Target:     $(TARGET)"
	@echo "ROM:        $(ROM)"
	@echo "ROM size:   $(ROM_SIZE)"

-include $(DEPS)

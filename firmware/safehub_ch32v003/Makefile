# CK-LAB SafeHub CH32V003F4P6 Companion Firmware Makefile
#
# Usage:
#   make all                          # Build all 3 board targets
#   make BOARD=SAFEHUB_5G             # Build SafeHub-5G only
#   make BOARD=SAFEHUB_ISO480         # Build SafeHub-Iso480 only
#   make BOARD=SAFEHUB_ISO480_CN      # Build SafeHub-Iso480-CN only
#   make flash BOARD=SAFEHUB_ISO480_CN  # Flash via minichlink + WCH-LinkE
#   make clean
#
# Override toolchain prefix if needed:
#   make PREFIX=riscv32-esp-elf-
#   make PREFIX=riscv64-unknown-elf-

PREFIX  ?= riscv-none-elf-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
OBJDUMP := $(PREFIX)objdump
SIZE    := $(PREFIX)size

BOARD   ?= SAFEHUB_ISO480_CN
BUILD   := build
LD      := ld/ch32v003f4p6.ld

ARCH_FLAGS := -march=rv32ec_zicsr -mabi=ilp32e -msmall-data-limit=8
CFLAGS  := $(ARCH_FLAGS) -Os -g -Wall -Wextra -Werror -std=c11 \
           -ffunction-sections -fdata-sections -fno-builtin -nostdlib \
           -Iinclude -DBOARD_$(BOARD) $(EXTRA_CFLAGS)
ASFLAGS := $(ARCH_FLAGS) -x assembler-with-cpp
LDFLAGS := $(ARCH_FLAGS) -T$(LD) -nostdlib -nostartfiles -Wl,--gc-sections \
           -Wl,-Map=$(BUILD)/$(TARGET).map

TARGET  := $(shell echo $(BOARD) | tr '[:upper:]' '[:lower:]')
SRCS_C  := src/drivers.c src/main.c
SRCS_S  := src/startup_ch32v003.S

.PHONY: all single flash clean

all:
	@$(MAKE) single BOARD=SAFEHUB_5G
	@$(MAKE) single BOARD=SAFEHUB_ISO480
	@$(MAKE) single BOARD=SAFEHUB_ISO480_CN

single: $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).lst
	@echo "=== Built $(BOARD) ==="
	@$(SIZE) $(BUILD)/$(TARGET).elf

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/$(TARGET).elf: $(SRCS_C) $(SRCS_S) $(LD) include/*.h | $(BUILD)
	$(CC) $(CFLAGS) $(SRCS_S) $(SRCS_C) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

# Shift LMA to physical Flash base 0x08000000 for WCH-LinkUtility / MounRiver
$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex --change-addresses 0x08000000 $< $@

$(BUILD)/$(TARGET).lst: $(BUILD)/$(TARGET).elf
	$(OBJDUMP) -d -S $< > $@

flash: $(BUILD)/$(TARGET).bin
	minichlink -w $< flash -b

clean:
	rm -rf $(BUILD)

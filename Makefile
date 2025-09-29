# ============================================================
#  Makefile 
# ============================================================

SRC_DIR := boot
BUILD   := build

MBR_BIN    := $(BUILD)/mbr.bin
LOADER_BIN := $(BUILD)/loader.bin
DISK_IMG   := $(BUILD)/disk.img

# ------------------------------------------------------------
#	Rules 
# ------------------------------------------------------------

all: $(DISK_IMG)

$(BUILD):
	mkdir -p $(BUILD)

$(MBR_BIN): $(SRC_DIR)/mbr.asm | $(BUILD)
	nasm -f bin $< -o $@

$(LOADER_BIN): $(SRC_DIR)/loader.asm | $(BUILD)
	nasm -f bin $< -o $@

$(DISK_IMG): $(MBR_BIN) $(LOADER_BIN)
	dd if=/dev/zero     of=$@ bs=512 count=2880 status=none
	dd if=$(MBR_BIN)    of=$@ bs=512 count=1   conv=notrunc status=none
	dd if=$(LOADER_BIN) of=$@ bs=512 seek=1    conv=notrunc status=none

run: $(DISK_IMG)
	qemu-system-i386 -hda $(DISK_IMG)

clean:
	rm -rf $(BUILD)

.PHONY: all run clean

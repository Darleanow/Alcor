# Makefile for Higher Half Kernel with Unified Bootloader
# Toolchain
ASM := nasm
CC := gcc
LD := ld
OBJCOPY := objcopy

# Directories
BUILD := build
BOOT := boot
KERNEL := kernel
DRIVERS := drivers
SCRIPTS := scripts

# Compiler flags
CFLAGS := -m32 -ffreestanding -fno-pie -fno-stack-protector -O2 -Wall -Wextra -I.
ASMFLAGS := -f elf32
LDFLAGS := -m elf_i386 -T $(SCRIPTS)/linker.ld

# Source files
KERNEL_C := $(shell find $(KERNEL) -name '*.c' 2>/dev/null)
KERNEL_ASM := $(shell find $(KERNEL) -name '*.asm' ! -name 'kernel_entry.asm' 2>/dev/null)
DRIVERS_C := $(shell find $(DRIVERS) -name '*.c' 2>/dev/null)
DRIVERS_ASM := $(shell find $(DRIVERS) -name '*.asm' 2>/dev/null)

# Object files
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(notdir $(KERNEL_C) $(DRIVERS_C))) \
        $(patsubst %.asm,$(BUILD)/%.o,$(notdir $(KERNEL_ASM) $(DRIVERS_ASM)))

# Colors for output
RED := \033[0;31m
GREEN := \033[0;32m
YELLOW := \033[1;33m
NC := \033[0m

.PHONY: all clean run debug info test

all: $(BUILD)/os.img

# Create disk image for testing
$(BUILD)/disk.img:
	@dd if=/dev/zero of=$@ bs=1M count=10 2>/dev/null
	@echo "Created 10MB disk image"

# Create the OS image with unified bootloader
$(BUILD)/os.img: $(BUILD)/bootloader.bin $(BUILD)/kernel.bin
	@echo -e "$(GREEN)=== Building OS Image ===$(NC)"
	@# Create a 10MB image
	@dd if=/dev/zero of=$@ bs=1M count=10 2>/dev/null
	@# Write bootloader to first sector (MBR)
	@dd if=$(BUILD)/bootloader.bin of=$@ conv=notrunc bs=512 count=1 2>/dev/null
	@# Write kernel starting at sector 2
	@dd if=$(BUILD)/kernel.bin of=$@ conv=notrunc bs=512 seek=1 2>/dev/null
	@echo -e "$(GREEN)[OK]$(NC) OS image created: $$(du -h $@ | cut -f1)"
	@# Display sizes
	@echo "  • Bootloader: $$(stat -c%s $(BUILD)/bootloader.bin) bytes (must be 512)"
	@echo "  • Kernel: $$(stat -c%s $(BUILD)/kernel.bin) bytes ($$(( ($$(stat -c%s $(BUILD)/kernel.bin) + 511) / 512 )) sectors)"

# Build the kernel binary
$(BUILD)/kernel.bin: $(BUILD)/kernel_entry.o $(OBJS)
	@echo -e "$(YELLOW)[LD]$(NC) Linking kernel..."
	@$(LD) $(LDFLAGS) $^ -o $(BUILD)/kernel.elf
	@$(OBJCOPY) -O binary $(BUILD)/kernel.elf $@
	@echo -e "$(GREEN)[OK]$(NC) Kernel: $$(stat -c%s $@) bytes"

# Compile kernel entry point
$(BUILD)/kernel_entry.o: $(KERNEL)/kernel_entry.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) kernel_entry.asm"
	@$(ASM) -f elf32 $< -o $@

# Compile unified bootloader (replaces mbr.bin + loader.bin)
$(BUILD)/bootloader.bin: $(BOOT)/bootloader.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) bootloader.asm (unified)"
	@$(ASM) -f bin $< -o $@
	@# Verify bootloader is exactly 512 bytes
	@SIZE=$$(stat -c%s $@); \
	if [ $$SIZE -ne 512 ]; then \
		echo -e "$(RED)[ERROR]$(NC) Bootloader size is $$SIZE bytes instead of 512!"; \
		exit 1; \
	fi

# C files compilation rules
$(BUILD)/%.o: $(KERNEL)/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/*/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(DRIVERS)/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(DRIVERS)/*/%.c | $(BUILD)
	@echo -e "$(YELLOW)[CC]$(NC) $<"
	@$(CC) $(CFLAGS) -c $< -o $@

# ASM files compilation rules
$(BUILD)/%.o: $(KERNEL)/%.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/%.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/%.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/*/%.asm | $(BUILD)
	@echo -e "$(YELLOW)[ASM]$(NC) $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

# Create build directory
$(BUILD):
	@mkdir -p $@
	@echo -e "$(GREEN)[OK]$(NC) Build directory created"

# Clean build files
clean:
	@rm -rf $(BUILD)
	@echo -e "$(GREEN)[OK]$(NC) Build directory cleaned"

# Run with QEMU
run: all $(BUILD)/disk.img
	@echo -e "$(GREEN)=== Launching QEMU ===$(NC)"
	@qemu-system-i386 \
		-drive format=raw,file=$(BUILD)/os.img,index=0,media=disk \
		-drive format=raw,file=$(BUILD)/disk.img,index=1,media=disk \
		-display sdl,gl=off -full-screen \
		-m 4096

# Run in windowed mode (easier for development)
run-window: all $(BUILD)/disk.img
	@echo -e "$(GREEN)=== Launching QEMU (windowed) ===$(NC)"
	@qemu-system-i386 \
		-drive format=raw,file=$(BUILD)/os.img,index=0,media=disk \
		-drive format=raw,file=$(BUILD)/disk.img,index=1,media=disk \
		-m 128

# Debug with QEMU monitor
debug: all
	@echo -e "$(YELLOW)=== Debug Mode ===$(NC)"
	@qemu-system-i386 \
		-drive format=raw,file=$(BUILD)/os.img \
		-monitor stdio \
		-d int,cpu_reset

# Debug with GDB
gdb: all
	@echo -e "$(YELLOW)=== GDB Debug Mode ===$(NC)"
	@echo "Starting QEMU in debug mode..."
	@echo "In another terminal, run:"
	@echo "  gdb $(BUILD)/kernel.elf"
	@echo "  (gdb) target remote localhost:1234"
	@echo "  (gdb) break kmain"
	@echo "  (gdb) continue"
	@qemu-system-i386 \
		-drive format=raw,file=$(BUILD)/os.img \
		-s -S \
		-monitor stdio

# Display information about the build
info: all
	@echo -e "$(GREEN)=== Build Information ===$(NC)"
	@echo "Bootloader size: $$(stat -c%s $(BUILD)/bootloader.bin) bytes"
	@echo "Kernel size: $$(stat -c%s $(BUILD)/kernel.bin) bytes"
	@echo "Kernel sectors: $$(( ($$(stat -c%s $(BUILD)/kernel.bin) + 511) / 512 ))"
	@echo "OS image size: $$(du -h $(BUILD)/os.img | cut -f1)"
	@echo ""
	@echo "Kernel symbols:"
	@nm -n $(BUILD)/kernel.elf | grep -E "kmain|_start" || true

# Test with minimal kernel
test: $(BUILD)/bootloader.bin
	@echo -e "$(YELLOW)=== Building Test Kernel ===$(NC)"
	@# Compile test kernel if exists, otherwise use main kernel
	@if [ -f kernel_test.c ]; then \
		echo "Using kernel_test.c"; \
		$(ASM) -f elf32 kernel_entry.asm -o $(BUILD)/kernel_entry.o; \
		$(CC) $(CFLAGS) -c kernel_test.c -o $(BUILD)/kernel_test.o; \
		$(LD) $(LDFLAGS) $(BUILD)/kernel_entry.o $(BUILD)/kernel_test.o -o $(BUILD)/kernel.elf; \
		$(OBJCOPY) -O binary $(BUILD)/kernel.elf $(BUILD)/kernel.bin; \
	else \
		echo "No test kernel found, using main kernel"; \
		make $(BUILD)/kernel.bin; \
	fi
	@# Create image
	@dd if=/dev/zero of=$(BUILD)/os.img bs=1M count=10 2>/dev/null
	@dd if=$(BUILD)/bootloader.bin of=$(BUILD)/os.img conv=notrunc bs=512 count=1 2>/dev/null
	@dd if=$(BUILD)/kernel.bin of=$(BUILD)/os.img conv=notrunc bs=512 seek=1 2>/dev/null
	@echo -e "$(GREEN)[OK]$(NC) Test image created"
	@# Run
	@qemu-system-i386 -drive format=raw,file=$(BUILD)/os.img -m 128

# Generate compile_commands.json for IDE support
compile_commands:
	@bear -- make clean all

# Help target
help:
	@echo -e "$(GREEN)=== Higher Half Kernel Makefile ===$(NC)"
	@echo ""
	@echo "Available targets:"
	@echo "  make          - Build the OS image"
	@echo "  make run      - Build and run in QEMU (full screen)"
	@echo "  make run-window - Build and run in QEMU (windowed)"
	@echo "  make debug    - Run with QEMU monitor"
	@echo "  make gdb      - Run with GDB debugging"
	@echo "  make test     - Build and run with test kernel"
	@echo "  make info     - Display build information"
	@echo "  make clean    - Remove build files"
	@echo "  make help     - Show this help"
	@echo ""
	@echo "Project structure expected:"
	@echo "  boot/bootloader.asm  OR  ./bootloader.asm"
	@echo "  kernel/kernel_entry.asm"
	@echo "  kernel/*.c"
	@echo "  scripts/linker.ld"
	@echo "  drivers/*.c (optional)"

# Shortcuts
r: run
rw: run-window
d: debug
g: gdb
t: test
i: info
c: clean
h: help

.DEFAULT_GOAL := all

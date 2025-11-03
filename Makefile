CC = gcc
LD = ld
AS = nasm
OBJCOPY = objcopy

# Flags
CFLAGS = -m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib \
         -I. -Wall -Wextra -O2 -g
LDFLAGS = -m elf_i386 -T scripts/linker.ld -nostdlib
ASFLAGS = -f elf32

# Directories
BUILD = build

# C source files
C_SOURCES = \
	kernel/kernel.c \
	drivers/ata/ata.c \
	kernel/fs/vfs/vfs.c \
	kernel/fs/fat16/fat16.c \
	kernel/fs/fd.c \
	kernel/fs/fs_init.c \
	kernel/io/io.c \
	kernel/standard/string.c \
	kernel/standard/standard.c \
	drivers/vga/vga_console.c \
	drivers/input/keyboard.c \
	drivers/timer/pit.c \
	kernel/arch/x86/gdt/gdt.c \
	kernel/arch/x86/idt/idt.c \
	kernel/arch/x86/pic/pic.c \
	kernel/arch/x86/tss/tss.c \
	kernel/memory/pmm.c \
	kernel/memory/vmm.c \
	kernel/memory/kheap.c \
	kernel/memory/bootstrap_alloc.c \
	kernel/scheduler/scheduler.c

# Kernel entry point
KERNEL_ENTRY_SRC = kernel/kernel_entry.asm
KERNEL_ENTRY_OBJ = $(BUILD)/kernel_entry.o

# Assembly source files
ASM_SOURCES = \
	kernel/arch/x86/gdt/gdt_flush.asm \
	kernel/arch/x86/idt/irq.asm \
	kernel/arch/x86/idt/isr.asm \
	kernel/scheduler/context_switch.asm

# Generate object file names
C_OBJECTS = $(addprefix $(BUILD)/, $(notdir $(C_SOURCES:.c=.o)))
ASM_OBJECTS = $(addprefix $(BUILD)/, $(notdir $(ASM_SOURCES:.asm=.o)))
ALL_OBJECTS = $(C_OBJECTS) $(ASM_OBJECTS)

# Output files
BOOTLOADER = $(BUILD)/bootloader.bin
KERNEL_ELF = $(BUILD)/kernel.elf
KERNEL_BIN = $(BUILD)/kernel.bin
OS_IMAGE = $(BUILD)/os.img
DISK_IMG = $(BUILD)/disk.img

# VPATH for source lookup
VPATH = kernel:kernel/fs:kernel/fs/vfs:kernel/fs/fat16:kernel/io:kernel/standard:kernel/arch/x86/gdt:kernel/arch/x86/idt:kernel/arch/x86/pic:kernel/arch/x86/tss:kernel/memory:kernel/scheduler:drivers:drivers/ata:drivers/vga:drivers/input:drivers/timer

# Default target
all: $(OS_IMAGE) $(DISK_IMG)
	@echo "✓ Build complete!"
	@echo "  OS image: $(OS_IMAGE)"
	@echo "  Run with: make run"

# Create OS image (bootloader + kernel)
$(OS_IMAGE): $(BOOTLOADER) $(KERNEL_BIN) | $(BUILD)
	@echo "[IMG] Creating OS image..."
	@dd if=/dev/zero of=$@ bs=1M count=10 2>/dev/null
	@dd if=$(BOOTLOADER) of=$@ conv=notrunc bs=512 count=1 2>/dev/null
	@dd if=$(KERNEL_BIN) of=$@ conv=notrunc bs=512 seek=1 2>/dev/null
	@echo "✓ OS image: $(OS_IMAGE)"

# Convert kernel ELF to binary
$(KERNEL_BIN): $(KERNEL_ELF)
	@echo "[BIN] Converting kernel to binary..."
	@$(OBJCOPY) -O binary $< $@
	@echo "✓ Kernel binary: $@ ($$(stat -c%s $@) bytes)"

# Link kernel
$(KERNEL_ELF): $(KERNEL_ENTRY_OBJ) $(ALL_OBJECTS) | $(BUILD)
	@echo "[LD] Linking kernel..."
	@$(LD) $(LDFLAGS) -o $@ $(KERNEL_ENTRY_OBJ) $(ALL_OBJECTS)
	@echo "✓ Kernel linked: $@"

# Compile bootloader (must be 512 bytes)
$(BOOTLOADER): boot/bootloader.asm | $(BUILD)
	@echo "[ASM] Compiling bootloader..."
	@$(AS) -f bin $< -o $@
	@if [ $$(stat -c%s $@) -ne 512 ]; then \
		echo "ERROR: Bootloader must be 512 bytes!"; \
		exit 1; \
	fi
	@echo "✓ Bootloader: $@ (512 bytes)"

# Compile kernel entry point
$(KERNEL_ENTRY_OBJ): $(KERNEL_ENTRY_SRC) | $(BUILD)
	@echo "[ASM] Compiling kernel entry point..."
	@$(AS) $(ASFLAGS) $< -o $@
	@echo "✓ Kernel entry: $@"

# Compile C files
$(BUILD)/%.o: %.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

# Compile ASM files
$(BUILD)/%.o: %.asm | $(BUILD)
	@echo "[ASM] $<"
	@$(AS) $(ASFLAGS) $< -o $@

# Create build directory
$(BUILD):
	@mkdir -p $(BUILD)

# Create disk image (only if it doesn't exist)
$(DISK_IMG): scripts/make_fat16.py | $(BUILD)
	@python3 $< $@

# Run in QEMU
run: $(OS_IMAGE) $(DISK_IMG)
	@echo "=== LAUNCHING QEMU ==="
	qemu-system-i386 \
		-drive format=raw,file=$(OS_IMAGE),index=0,media=disk \
		-drive format=raw,file=$(DISK_IMG),index=1,media=disk \
		-m 4096

# Debug with GDB
debug: $(OS_IMAGE) $(DISK_IMG)
	@echo "=== DEBUG MODE ==="
	@echo "Run in another terminal: gdb $(KERNEL_ELF)"
	@echo "Then: target remote localhost:1234"
	qemu-system-i386 \
		-drive format=raw,file=$(OS_IMAGE) \
		-drive format=raw,file=$(DISK_IMG) \
		-s -S -m 4096

# Clean
clean:
	@rm -rf $(BUILD)
	@echo "✓ Cleaned"

# Info
info: $(OS_IMAGE)
	@echo "=== BUILD INFO ==="
	@echo "Bootloader: $$(stat -c%s $(BOOTLOADER)) bytes"
	@echo "Kernel:     $$(stat -c%s $(KERNEL_BIN)) bytes"
	@echo "OS image:   $$(stat -c%s $(OS_IMAGE)) bytes"
	@echo "Disk image: $$(stat -c%s $(DISK_IMG) 2>/dev/null || echo 'not created') bytes"
	@echo "Objects:    $$(ls $(BUILD)/*.o 2>/dev/null | wc -l)"

.PHONY: all run debug clean info
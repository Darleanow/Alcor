# Toolchain
ASM := nasm
CC := gcc
LD := ld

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
KERNEL_C := $(shell find $(KERNEL) -name '*.c')
KERNEL_ASM := $(shell find $(KERNEL) -name '*.asm' ! -name 'kernel_entry.asm')
DRIVERS_C := $(shell find $(DRIVERS) -name '*.c' 2>/dev/null)
DRIVERS_ASM := $(shell find $(DRIVERS) -name '*.asm' 2>/dev/null)

# Object files
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(notdir $(KERNEL_C) $(DRIVERS_C))) \
        $(patsubst %.asm,$(BUILD)/%.o,$(notdir $(KERNEL_ASM) $(DRIVERS_ASM)))

.PHONY: all clean run debug

all: $(BUILD)/os.img

$(BUILD)/disk.img:
	@dd if=/dev/zero of=$@ bs=1M count=10 2>/dev/null
	@echo "Created 10MB disk image"

$(BUILD)/os.img: $(BUILD)/mbr.bin $(BUILD)/loader.bin $(BUILD)/kernel.bin
	@echo "=== Building OS Image ==="
	@cat $^ > $@
	@truncate -s 30K $@
	@echo "OS image: $$(stat -c%s $@) bytes"

$(BUILD)/kernel.bin: $(BUILD)/kernel_entry.o $(OBJS)
	@$(LD) $(LDFLAGS) $^ -o $(BUILD)/kernel.elf
	@objcopy -O binary $(BUILD)/kernel.elf $@
	@echo "Kernel: $$(stat -c%s $@) bytes"

$(BUILD)/kernel_entry.o: $(KERNEL)/kernel_entry.asm | $(BUILD)
	@$(ASM) -f elf32 $< -o $@

$(BUILD)/%.bin: $(BOOT)/%.asm | $(BUILD)
	@$(ASM) -f bin $< -o $@

# C files
$(BUILD)/%.o: $(KERNEL)/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/*/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(DRIVERS)/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(DRIVERS)/*/%.c | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

# ASM files
$(BUILD)/%.o: $(KERNEL)/%.asm | $(BUILD)
	@echo "[ASM] $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/%.asm | $(BUILD)
	@echo "[ASM] $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/%.asm | $(BUILD)
	@echo "[ASM] $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(KERNEL)/*/*/*/%.asm | $(BUILD)
	@echo "[ASM] $<"
	@$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD):
	@mkdir -p $@

clean:
	@rm -rf $(BUILD)
	@echo "Build directory cleaned"

run: all $(BUILD)/disk.img
	@qemu-system-i386 \
		-drive format=raw,file=$(BUILD)/os.img,index=0,media=disk \
		-drive format=raw,file=$(BUILD)/disk.img,index=1,media=disk \
		-display sdl,gl=off -full-screen

debug: all
	@qemu-system-i386 -drive format=raw,file=$(BUILD)/os.img -monitor stdio -d int,cpu_reset

compile_commands: 
	bear -- make clean all

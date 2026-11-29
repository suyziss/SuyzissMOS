CC := clang
LD := ld.lld
TARGET := --target=aarch64-none-elf
BUILD := build

CFLAGS := $(TARGET) -mcpu=cortex-a53 -ffreestanding -fno-builtin \
          -fno-stack-protector -fno-pic -fno-unwind-tables \
          -fno-asynchronous-unwind-tables -mstrict-align -O2 \
          -Wall -Wextra -Werror -std=c11
ASFLAGS := $(TARGET) -mcpu=cortex-a53 -ffreestanding -O2
LDFLAGS := -m aarch64elf -T linker.ld -nostdlib --gc-sections \
           -Map=$(BUILD)/suyzissos.map

OBJS := $(BUILD)/boot.o $(BUILD)/vectors.o $(BUILD)/main.o \
        $(BUILD)/exception.o $(BUILD)/uart_pl011.o

.PHONY: all clean run
all: $(BUILD)/suyzissos.elf

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.o: arch/aarch64/boot.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/vectors.o: arch/aarch64/vectors.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/main.o: kernel/main.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/exception.o: kernel/exception.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/uart_pl011.o: kernel/drivers/uart_pl011.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/suyzissos.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) $(OBJS) -o $@

run: $(BUILD)/suyzissos.elf
	qemu-system-aarch64 -machine virt -cpu cortex-a53 -m 256M \
		-display none -serial stdio -monitor none \
		-kernel $(BUILD)/suyzissos.elf

clean:
	rm -rf $(BUILD)

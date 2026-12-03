CROSS_COMPILE ?= arm-none-eabi-
CC := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
SIZE := $(CROSS_COMPILE)size

BUILD := build
TARGET := $(BUILD)/smart-energy-meter
SOURCES := $(wildcard firmware/*.c)
OBJECTS := $(patsubst firmware/%.c,$(BUILD)/%.o,$(SOURCES))
MCU := -mcpu=cortex-m3 -mthumb
CFLAGS := $(MCU) -std=c11 -Os -ffreestanding -ffunction-sections -fdata-sections \
	-Wall -Wextra -Werror -MMD -MP
LDFLAGS := $(MCU) -nostartfiles --specs=nano.specs --specs=nosys.specs \
	-T firmware/stm32f103c8.ld -Wl,--gc-sections,-Map,$(TARGET).map

.PHONY: all clean
all: $(TARGET).bin

$(BUILD)/%.o: firmware/%.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJECTS) firmware/stm32f103c8.ld
	$(CC) $(LDFLAGS) $(OBJECTS) -lm -o $@
	$(SIZE) $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

clean:
	$(RM) -r $(BUILD)

-include $(OBJECTS:.o=.d)

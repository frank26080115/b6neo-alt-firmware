# Run from the repository root: make -f sfg/Makefile
CROSS_COMPILE ?= arm-none-eabi-
PYTHON ?= python
CC := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy

SFG_SCALE ?= 1
SFG_SHOW_FPS ?= 0
SFG_AUTO_FIRE_MODE ?= 1
SFG_INFINITE_HEALTH ?= 0
SFG_INFINITE_AMMO ?= 0
SFG_LTO ?= 1

BUILD_DIR := build/sfg
ifneq ($(SFG_SCALE)$(SFG_SHOW_FPS)$(SFG_AUTO_FIRE_MODE)$(SFG_INFINITE_HEALTH)$(SFG_INFINITE_AMMO),10100)
BUILD_DIR := $(BUILD_DIR)/scale$(SFG_SCALE)-fps$(SFG_SHOW_FPS)-fire$(SFG_AUTO_FIRE_MODE)-health$(SFG_INFINITE_HEALTH)-ammo$(SFG_INFINITE_AMMO)
endif
ifeq ($(SFG_LTO),0)
BUILD_DIR := $(BUILD_DIR)/no-lto
endif
TARGET := $(BUILD_DIR)/b6neo-sfg
LINKER_SCRIPT := linker/b6neo_app.ld
SOURCES := sfg/main_b6neo.c sfg/port_b6neo.c sfg/b6neo_input.c src/misc_io.c
STARTUP := src/platform/startup_stm32f103xe.s
OBJECTS := $(SOURCES:%.c=$(BUILD_DIR)/%.o) $(STARTUP:%.s=$(BUILD_DIR)/%.o)

ARCH_FLAGS := -mcpu=cortex-m3 -mthumb
CPPFLAGS := -DSTM32F103xE -DB6NEO_STANDALONE_GAME -Iinc -Isfg \
            -Ilibs/CMSIS/Core/Include -Ilibs/cmsis-device-f1/Include -Ilibs/stm32f1xx-hal-driver/Inc \
            -DB6NEO_SFG_SCALE=$(SFG_SCALE) -DB6NEO_SFG_SHOW_FPS=$(SFG_SHOW_FPS) \
            -DSFG_AUTO_FIRE_MODE=$(SFG_AUTO_FIRE_MODE) -DSFG_INFINITE_HEALTH=$(SFG_INFINITE_HEALTH) \
            -DSFG_INFINITE_AMMO=$(SFG_INFINITE_AMMO)
LTO_FLAGS := $(if $(filter 1,$(SFG_LTO)),-flto)
CFLAGS := -std=c11 -O3 -g3 -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -fstack-usage $(LTO_FLAGS)
LDFLAGS := -nostartfiles --specs=nano.specs --specs=nosys.specs \
           -Wl,--defsym=__app_stack_reserve=8192,--nmagic,-z,noexecstack,--gc-sections,-Map=$(TARGET).map \
           -T$(LINKER_SCRIPT)

ifeq ($(OS),Windows_NT)
make_directory = powershell.exe -NoProfile -NonInteractive -Command "[void][IO.Directory]::CreateDirectory('$@')"
else
make_directory = mkdir -p "$@"
endif

.PHONY: all
.DELETE_ON_ERROR:
.SECONDEXPANSION:

all: $(TARGET).bin
	@$(PYTHON) tools/report_memory.py gcc "$(TARGET).bin" "$(TARGET).map"

$(TARGET).bin: $(TARGET).elf tools/flash.py
	$(OBJCOPY) -O binary "$<" "$@"
	$(PYTHON) tools/flash.py --check "$@"

$(TARGET).elf: $(OBJECTS) $(LINKER_SCRIPT) sfg/Makefile
	$(CC) $(ARCH_FLAGS) $(CFLAGS) $(LDFLAGS) $(OBJECTS) -o "$@"

$(BUILD_DIR)/%.o: %.c sfg/Makefile | $$(@D)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/%.o: %.s sfg/Makefile | $$(@D)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) -g -x assembler-with-cpp -c "$<" -o "$@"

$(sort $(patsubst %/,%,$(dir $(OBJECTS)))):
	$(make_directory)

-include $(OBJECTS:.o=.d)

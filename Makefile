CROSS_COMPILE ?= arm-none-eabi-
TOOLCHAIN ?= gcc
PYTHON ?= python
B6NEO_DEBUG ?= 0
B6NEO_DEMO ?= 0
B6NEO_SPLASH ?= 1
B6NEO_GAME ?= 1
B6NEO_USE_OLD_FACTORY_CALIBRATION ?= 0

# Debug builds previously forced these features off.
# ifeq ($(B6NEO_DEBUG),1)
# override ENABLE_SPLASH := 0
# override ENABLE_GAME := 0
# endif
ENABLE_SPLASH := $(B6NEO_SPLASH)
ENABLE_GAME := $(B6NEO_GAME)

ifeq ($(TOOLCHAIN),keil)
KEIL_DIR ?= C:/Keil_v5
ARMCLANG_BIN := $(KEIL_DIR)/ARM/ARMCLANG/bin
CC := "$(ARMCLANG_BIN)/armclang.exe"
ARMLINK := "$(ARMCLANG_BIN)/armlink.exe"
FROMELF := "$(ARMCLANG_BIN)/fromelf.exe"
BUILD_DIR := $(if $(filter 1,$(B6NEO_DEBUG)),build/keil-debug,build/keil)
LINKER_SCRIPT := linker/b6neo_app.sct
TARGET_FLAGS := --target=arm-arm-none-eabi
else ifeq ($(TOOLCHAIN),gcc)
CC := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
BUILD_DIR := $(if $(filter 1,$(B6NEO_DEBUG)),build/debug,build)
LINKER_SCRIPT := linker/b6neo_app.ld
else
$(error Unsupported TOOLCHAIN '$(TOOLCHAIN)'. Use gcc or keil)
endif

ifeq ($(B6NEO_DEMO),1)
BUILD_DIR := $(BUILD_DIR)/demo
endif

ifneq ($(ENABLE_SPLASH)$(ENABLE_GAME),11)
BUILD_DIR := $(BUILD_DIR)/splash-$(ENABLE_SPLASH)-game-$(ENABLE_GAME)
endif

ifeq ($(B6NEO_USE_OLD_FACTORY_CALIBRATION),1)
BUILD_DIR := $(BUILD_DIR)/old-calibration
FACTORY_CALIBRATION_FLAGS := -DB6NEO_USE_OLD_FACTORY_CALIBRATION
endif
TARGET := $(BUILD_DIR)/b6neo
HAL_DIR := libs/stm32f1xx-hal-driver
USB_DEVICE_DIR := libs/stm32-mw-usb-device-2.11.7
LVGL_DIR := libs/lvgl-6.1.2
CMSIS_CORE_INC ?= libs/CMSIS/Core/Include
CMSIS_DEVICE_INC ?= libs/cmsis-device-f1/Include
B6NEO_MEMORY_TRACE ?= 0

C_SOURCES := $(wildcard src/*.c src/data/*.c src/middle/*.c src/platform/*.c)
ifeq ($(ENABLE_SPLASH),0)
C_SOURCES := $(filter-out src/data/splash.c,$(C_SOURCES))
endif
ifeq ($(ENABLE_GAME),0)
C_SOURCES := $(filter-out src/game.c src/data/game_sprites.c,$(C_SOURCES))
endif
C_SOURCES += $(addprefix $(HAL_DIR)/Src/,stm32f1xx_hal.c stm32f1xx_hal_cortex.c \
             stm32f1xx_hal_adc.c stm32f1xx_hal_adc_ex.c stm32f1xx_hal_dma.c \
             stm32f1xx_hal_flash.c stm32f1xx_hal_flash_ex.c stm32f1xx_hal_i2c.c stm32f1xx_hal_iwdg.c \
             stm32f1xx_hal_tim.c stm32f1xx_hal_tim_ex.c \
             stm32f1xx_hal_gpio.c stm32f1xx_hal_rcc.c stm32f1xx_hal_rcc_ex.c \
             stm32f1xx_hal_pcd.c stm32f1xx_hal_pcd_ex.c stm32f1xx_ll_usb.c)
C_SOURCES += $(addprefix $(USB_DEVICE_DIR)/Core/Src/,usbd_core.c usbd_ctlreq.c usbd_ioreq.c)
C_SOURCES += $(USB_DEVICE_DIR)/Class/CDC/Src/usbd_cdc.c
C_SOURCES += $(wildcard $(LVGL_DIR)/src/*/*.c)
ASM_SOURCES := $(wildcard src/platform/*.s)
OBJECTS := $(C_SOURCES:%.c=$(BUILD_DIR)/%.o) $(ASM_SOURCES:%.s=$(BUILD_DIR)/%.o)
OBJECT_DIRS := $(sort $(patsubst %/,%,$(dir $(OBJECTS))))

ARCH_FLAGS := $(TARGET_FLAGS) -mcpu=cortex-m3 -mthumb
CPPFLAGS := -DSTM32F103xE -DLV_CONF_INCLUDE_SIMPLE -Iinc -I$(LVGL_DIR) -I"$(CMSIS_CORE_INC)" -I"$(CMSIS_DEVICE_INC)" \
            -I$(HAL_DIR)/Inc -I$(USB_DEVICE_DIR)/Core/Inc -I$(USB_DEVICE_DIR)/Class/CDC/Inc -Ilibs/embedded_cli \
            -DB6NEO_MEMORY_TRACE=$(B6NEO_MEMORY_TRACE) -DB6NEO_DEBUG=$(B6NEO_DEBUG) \
            -DB6NEO_SPLASH=$(ENABLE_SPLASH) -DB6NEO_GAME=$(ENABLE_GAME) -DB6NEO_DEMO=$(B6NEO_DEMO) \
            $(FACTORY_CALIBRATION_FLAGS)
CFLAGS := -std=c11 -Os -g3 -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections
ifeq ($(TOOLCHAIN),keil)
LDFLAGS := --scatter="$(LINKER_SCRIPT)" --entry=Reset_Handler --keep="startup_stm32f103xe.o(.isr_vector)" --map --list="$(TARGET).map"
else
LDFLAGS := -nostartfiles --specs=nosys.specs -T$(LINKER_SCRIPT)
LDFLAGS += -Wl,--nmagic,-z,noexecstack,--gc-sections,-Map=$(TARGET).map
endif

ifeq ($(OS),Windows_NT)
make_directory = powershell.exe -NoProfile -NonInteractive -Command "[void][IO.Directory]::CreateDirectory('$@')"
else
make_directory = mkdir -p "$@"
endif

.PHONY: all memory
.DELETE_ON_ERROR:
.SECONDEXPANSION:

all: memory

memory: $(TARGET).bin
	@$(PYTHON) tools/report_memory.py $(TOOLCHAIN) "$(TARGET).bin" "$(TARGET).map"

ifeq ($(TOOLCHAIN),keil)
$(TARGET).bin: $(TARGET).axf
	$(FROMELF) --bin --output="$@" "$<"

$(TARGET).axf: $(OBJECTS) $(LINKER_SCRIPT) Makefile
	$(file >$(TARGET).via,$(foreach object,$(OBJECTS),"$(object)" ))
	$(ARMLINK) $(LDFLAGS) --via="$(TARGET).via" --output="$@"
else
$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary "$<" "$@"

$(TARGET).elf: $(OBJECTS) $(LINKER_SCRIPT) Makefile
	$(CC) $(ARCH_FLAGS) $(LDFLAGS) $(OBJECTS) -o "$@"
endif

$(BUILD_DIR)/%.o: %.c Makefile | $$(@D)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/%.o: %.s Makefile | $$(@D)
	$(CC) $(ARCH_FLAGS) -g -x assembler-with-cpp -c "$<" -o "$@"

$(OBJECT_DIRS):
	$(make_directory)

-include $(OBJECTS:.o=.d)

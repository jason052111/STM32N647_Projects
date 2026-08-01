PROJECT_NAME := 01_LED_Appli
PROJECT_DIR := Projects/01_LED
BUILD_DIR := build/01_LED

PREFIX ?= arm-none-eabi-
CC := $(PREFIX)gcc
AS := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE := $(PREFIX)size

CPU := -mcpu=cortex-m55 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
DEFS := -DUSE_HAL_DRIVER -DSTM32N647xx

INCLUDES := \
  -I$(PROJECT_DIR)/Appli/Core/Inc \
  -I$(PROJECT_DIR)/Secure_nsclib \
  -IDrivers/BSP \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc/Legacy \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Device/ST/STM32N6xx/Include \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Include

HAL_DIR := STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src

C_SOURCES := \
  $(PROJECT_DIR)/Appli/Core/Src/main.c \
  $(PROJECT_DIR)/Appli/Core/Src/secure_nsc.c \
  $(PROJECT_DIR)/Appli/Core/Src/stm32n6xx_hal_msp.c \
  $(PROJECT_DIR)/Appli/Core/Src/stm32n6xx_it.c \
  $(PROJECT_DIR)/Appli/Core/Src/system_stm32n6xx_s.c \
  $(PROJECT_DIR)/STM32CubeIDE/Appli/Application/User/Core/syscalls.c \
  $(PROJECT_DIR)/STM32CubeIDE/Appli/Application/User/Core/sysmem.c \
  Drivers/BSP/LED/led.c \
  $(HAL_DIR)/stm32n6xx_hal.c \
  $(HAL_DIR)/stm32n6xx_hal_cortex.c \
  $(HAL_DIR)/stm32n6xx_hal_dma.c \
  $(HAL_DIR)/stm32n6xx_hal_dma_ex.c \
  $(HAL_DIR)/stm32n6xx_hal_exti.c \
  $(HAL_DIR)/stm32n6xx_hal_gpio.c \
  $(HAL_DIR)/stm32n6xx_hal_pwr.c \
  $(HAL_DIR)/stm32n6xx_hal_pwr_ex.c \
  $(HAL_DIR)/stm32n6xx_hal_rcc.c \
  $(HAL_DIR)/stm32n6xx_hal_rcc_ex.c \
  $(HAL_DIR)/stm32n6xx_hal_rif.c \
  $(HAL_DIR)/stm32n6xx_hal_tim.c \
  $(HAL_DIR)/stm32n6xx_hal_tim_ex.c \
  $(HAL_DIR)/stm32n6xx_hal_xspi.c

ASM_SOURCES := \
  $(PROJECT_DIR)/STM32CubeIDE/Appli/Application/User/Startup/startup_stm32n647x0hxq.s

LDSCRIPT := $(PROJECT_DIR)/STM32CubeIDE/Appli/STM32N647X0HXQ_ROMxspi2_RAMxspi1.ld

OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SOURCES)) \
           $(patsubst %.s,$(BUILD_DIR)/%.o,$(ASM_SOURCES))

CFLAGS := $(CPU) -std=gnu11 -Os -g0 -Wall -ffunction-sections -fdata-sections -MMD -MP -mcmse $(DEFS) $(INCLUDES)
ASFLAGS := $(CPU) -x assembler-with-cpp $(DEFS) $(INCLUDES)
LDFLAGS := $(CPU) -T$(LDSCRIPT) \
  -Wl,-Map=$(BUILD_DIR)/$(PROJECT_NAME).map \
  -Wl,--gc-sections \
  -Wl,--print-memory-usage \
  --specs=nano.specs \
  --specs=nosys.specs \
  -Wl,--start-group -lc -lm -Wl,--end-group

all: $(BUILD_DIR)/$(PROJECT_NAME).elf $(BUILD_DIR)/$(PROJECT_NAME).bin $(BUILD_DIR)/appli.hex

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/$(PROJECT_NAME).elf: $(OBJECTS) $(LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR)/appli.hex: $(BUILD_DIR)/$(PROJECT_NAME).bin
	$(OBJCOPY) -I binary $< --change-addresses 0x70100400 -O ihex $@

clean:
	rm -rf $(BUILD_DIR)

-include $(OBJECTS:.o=.d)

.PHONY: all clean

PROJECT_NAME := 991_AI_People_Detection
PROJECT_DIR := Projects/99_Applications/991_AI_People_Detection

PREFIX ?= arm-none-eabi-
CC := $(PREFIX)gcc
AS := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE := $(PREFIX)size
STM32_SIGNING_TOOL ?= STM32_SigningTool_CLI

CPU := -mcpu=cortex-m55 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
COMMON_DEFS := -DUSE_HAL_DRIVER -DSTM32N647xx

FSBL_NAME := 991_AI_People_Detection_FSBL
FSBL_BUILD_DIR := build/991_AI_People_Detection/FSBL
FSBL_LDSCRIPT := $(PROJECT_DIR)/STM32CubeIDE/FSBL/STM32N647X0HXQ_AXISRAM2_fsbl.ld
FSBL_TRUSTED_BIN := $(FSBL_BUILD_DIR)/$(FSBL_NAME)-trusted.bin
FSBL_HEX := $(FSBL_BUILD_DIR)/fsbl.hex

FSBL_INCLUDES := \
  -I$(PROJECT_DIR)/FSBL/Core/Inc \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Device/ST/STM32N6xx/Include \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc/Legacy \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/boot \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/sal \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/nor_sfdp \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/psram \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/sdcard \
  -ISTM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/user \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Include \
  -IDrivers/BSP/NORFlash \
  -IDrivers/BSP/HyperRAM

include configs/991_AI_People_Detection_fsbl_sources.mk

FSBL_OBJECTS := $(patsubst %.c,$(FSBL_BUILD_DIR)/%.o,$(FSBL_C_SOURCES)) \
                $(patsubst %.s,$(FSBL_BUILD_DIR)/%.o,$(FSBL_ASM_SOURCES))

FSBL_CFLAGS := $(CPU) -std=gnu11 -Os -g0 -Wall -ffunction-sections -fdata-sections -MMD -MP -mcmse $(COMMON_DEFS) $(FSBL_INCLUDES)
FSBL_ASFLAGS := $(CPU) -x assembler-with-cpp $(COMMON_DEFS) $(FSBL_INCLUDES)
FSBL_LDFLAGS := $(CPU) -T$(FSBL_LDSCRIPT) \
  -Wl,-Map=$(FSBL_BUILD_DIR)/$(FSBL_NAME).map \
  -Wl,--gc-sections \
  -Wl,--print-memory-usage \
  --specs=nano.specs \
  --specs=nosys.specs \
  -Wl,--start-group -lc -lm -Wl,--end-group

all: fsbl

fsbl: $(FSBL_BUILD_DIR)/$(FSBL_NAME).elf $(FSBL_BUILD_DIR)/$(FSBL_NAME).bin $(FSBL_HEX)

$(FSBL_BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(FSBL_CFLAGS) -c $< -o $@

$(FSBL_BUILD_DIR)/%.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(FSBL_ASFLAGS) -c $< -o $@

$(FSBL_BUILD_DIR)/$(FSBL_NAME).elf: $(FSBL_OBJECTS) $(FSBL_LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CC) $(FSBL_OBJECTS) $(FSBL_LDFLAGS) -o $@
	$(SIZE) $@

$(FSBL_BUILD_DIR)/%.bin: $(FSBL_BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary $< $@

$(FSBL_TRUSTED_BIN): $(FSBL_BUILD_DIR)/$(FSBL_NAME).bin
	$(STM32_SIGNING_TOOL) -bin $< -nk -of 0x80000000 -t fsbl -o $@ -hv 2.3 -dump $@

$(FSBL_HEX): $(FSBL_TRUSTED_BIN)
	$(OBJCOPY) -I binary $< --change-addresses 0x70000000 -O ihex $@

clean:
	rm -rf build/991_AI_People_Detection

-include $(FSBL_OBJECTS:.o=.d)

.PHONY: all fsbl clean

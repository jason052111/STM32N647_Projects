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

include configs/991_AI_People_Detection_fsbl_sources.mk
include configs/991_AI_People_Detection_appli_sources.mk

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

APPLI_NAME := 991_AI_People_Detection_Appli
APPLI_BUILD_DIR := build/991_AI_People_Detection/Appli
APPLI_LDSCRIPT := $(PROJECT_DIR)/STM32CubeIDE/Appli/STM32N647X0HXQ_ROMxspi2_RAMxspi1.ld
APPLI_HEX := $(APPLI_BUILD_DIR)/appli.hex

APPLI_DEFS := $(COMMON_DEFS) \
  -DNDEBUG \
  -D__STDC_FORMAT_MACROS=1 \
  -DBSP_UART_RX_DISABLE \
  -DTX_SINGLE_MODE_SECURE \
  -DTX_INCLUDE_USER_DEFINE_FILE \
  -DTX_HAS_PARALLEL_NETWORKS=0 \
  -DAPP_HAS_PARALLEL_NETWORKS=0 \
  -DTX_EXECUTION_PROFILE_ENABLE \
  -DLL_ATON_PLATFORM=LL_ATON_PLAT_STM32N6 \
  -DLL_ATON_OSAL=LL_ATON_OSAL_THREADX \
  -DLL_ATON_SW_FALLBACK

APPLI_INCLUDES := \
  -I$(PROJECT_DIR)/Appli/Core/Inc \
  -I$(PROJECT_DIR)/Secure_nsclib \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Device/ST/STM32N6xx/Include \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Inc/Legacy \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/Include \
  -I$(PROJECT_DIR)/Drivers/BSP/BUS \
  -IDrivers/BSP/HyperRAM \
  -I$(PROJECT_DIR)/Drivers/BSP/LCD \
  -IDrivers/BSP/LED \
  -IDrivers/BSP/NORFlash \
  -IDrivers/BSP/UART \
  -ISTM32Cube_FW_N6_V1.0.0/Drivers/CMSIS/DSP/Include \
  -IMiddlewares/THREADX/ports/cortex_m55/gnu/inc \
  -IMiddlewares/THREADX/common/inc \
  -IMiddlewares/THREADX/utility/execution_profile_kit \
  -I$(PROJECT_DIR)/Appli/ThreadX/App \
  -IMiddlewares/STM32_MW_ISP/isp/Inc \
  -IMiddlewares/STM32_MW_ISP/evision/Inc \
  -I$(PROJECT_DIR)/Appli/STM32_MW_ISP \
  -IMiddlewares/STM32_MW_CAMERA \
  -IMiddlewares/STM32_MW_CAMERA/sensors \
  -IMiddlewares/STM32_MW_CAMERA/sensors/imx335 \
  -I$(PROJECT_DIR)/Appli/STM32_MW_CAMERA \
  -IMiddlewares/AI/Inc \
  -IMiddlewares/AI/Npu/ll_aton \
  -IMiddlewares/AI/Npu/Devices/STM32N6XX \
  -IMiddlewares/STM32_VISION_MODELS_PP/Inc \
  -ISTM32Cube_FW_N6_V1.0.0/Utilities/lcd \
  -I$(PROJECT_DIR)/Model

APPLI_C_OBJECTS := $(patsubst %.c,$(APPLI_BUILD_DIR)/%.o,$(APPLI_C_SOURCES))
APPLI_ASM_OBJECTS := $(patsubst %.s,$(APPLI_BUILD_DIR)/%.o,$(filter %.s,$(APPLI_ASM_SOURCES))) \
                     $(patsubst %.S,$(APPLI_BUILD_DIR)/%.o,$(filter %.S,$(APPLI_ASM_SOURCES)))
APPLI_OBJECTS := $(APPLI_C_OBJECTS) $(APPLI_ASM_OBJECTS)

APPLI_LIBDIRS := \
  -LMiddlewares/STM32_MW_ISP/evision/Lib \
  -LMiddlewares/AI/Lib/GCC/ARMCortexM55

APPLI_LIBS := \
  -ln6-evision-awb_gcc \
  -ln6-evision-st-ae_gcc \
  -l:NetworkRuntime1200_CM55_GCC.a

APPLI_CFLAGS := $(CPU) -std=gnu11 -Os -g0 -Wall -ffunction-sections -fdata-sections -MMD -MP -mcmse $(APPLI_DEFS) $(APPLI_INCLUDES)
APPLI_ASFLAGS := $(CPU) -x assembler-with-cpp $(APPLI_DEFS) $(APPLI_INCLUDES)
APPLI_LDFLAGS := $(CPU) -T$(APPLI_LDSCRIPT) \
  -Wl,-Map=$(APPLI_BUILD_DIR)/$(APPLI_NAME).map \
  -Wl,--gc-sections \
  -Wl,--print-memory-usage \
  --specs=nano.specs \
  --specs=nosys.specs \
  -u _printf_float \
  -Wl,--no-warn-rwx-segments \
  $(APPLI_LIBDIRS) \
  -Wl,--start-group $(APPLI_LIBS) -lc -lm -Wl,--end-group

all: fsbl appli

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
	$(STM32_SIGNING_TOOL) -bin $< -nk -of 0x80000000 -t fsbl -o $@ -hv 2.3 -align -dump $@

$(FSBL_HEX): $(FSBL_TRUSTED_BIN)
	$(OBJCOPY) -I binary $< --change-addresses 0x70000000 -O ihex $@

appli: $(APPLI_BUILD_DIR)/$(APPLI_NAME).elf $(APPLI_BUILD_DIR)/$(APPLI_NAME).bin $(APPLI_HEX)

$(APPLI_BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(APPLI_CFLAGS) -c $< -o $@

$(APPLI_BUILD_DIR)/%.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(APPLI_ASFLAGS) -c $< -o $@

$(APPLI_BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) $(APPLI_ASFLAGS) -c $< -o $@

$(APPLI_BUILD_DIR)/$(APPLI_NAME).elf: $(APPLI_OBJECTS) $(APPLI_LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CC) $(APPLI_OBJECTS) $(APPLI_LDFLAGS) -o $@
	$(SIZE) $@

$(APPLI_BUILD_DIR)/%.bin: $(APPLI_BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary $< $@

$(APPLI_HEX): $(APPLI_BUILD_DIR)/$(APPLI_NAME).bin
	$(OBJCOPY) -I binary $< --change-addresses 0x70100400 -O ihex $@

clean:
	rm -rf build/991_AI_People_Detection

-include $(FSBL_OBJECTS:.o=.d)
-include $(APPLI_OBJECTS:.o=.d)

.PHONY: all fsbl appli clean

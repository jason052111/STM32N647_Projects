FSBL_C_SOURCES := \
  $(PROJECT_DIR)/FSBL/Core/Src/system_stm32n6xx_fsbl.c \
  $(PROJECT_DIR)/FSBL/Core/Src/extmem_manager.c \
  $(PROJECT_DIR)/FSBL/Core/Src/main.c \
  $(PROJECT_DIR)/FSBL/Core/Src/stm32n6xx_hal_msp.c \
  $(PROJECT_DIR)/FSBL/Core/Src/stm32n6xx_it.c \
  $(PROJECT_DIR)/STM32CubeIDE/FSBL/Application/User/Core/syscalls.c \
  $(PROJECT_DIR)/STM32CubeIDE/FSBL/Application/User/Core/sysmem.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_cortex.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_dma.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_dma_ex.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_exti.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_gpio.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pwr.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pwr_ex.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_rcc.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_rcc_ex.c \
  STM32Cube_FW_N6_V1.0.0/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_xspi.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/boot/stm32_boot_xip.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/stm32_extmem.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/psram/stm32_psram_driver.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/sal/stm32_sal_sd.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/sal/stm32_sal_xspi.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/sdcard/stm32_sdcard_driver.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/nor_sfdp/stm32_sfdp_data.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/nor_sfdp/stm32_sfdp_driver.c \
  STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager/user/stm32_user_driver.c \
  Drivers/BSP/HyperRAM/hyperram.c \
  Drivers/BSP/NORFlash/extmem_user_driver.c \
  Drivers/BSP/NORFlash/norflash.c \
  Drivers/BSP/NORFlash/norflash_by25fq128el.c \
  Drivers/BSP/NORFlash/norflash_mx25um25645g.c \
  Drivers/BSP/NORFlash/norflash_xspi.c

FSBL_ASM_SOURCES := \
  $(PROJECT_DIR)/STM32CubeIDE/FSBL/Application/User/Startup/startup_stm32n647x0hxq_fsbl.s

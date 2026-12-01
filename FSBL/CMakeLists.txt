cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release")
endif()

set(STM32_MCU_FLAGS "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse")
set(STM32_LINKER_SCRIPT STM32N657XX_AXISRAM2_fsbl.ld)
set(STM32_LINKER_OPTION "")

set(CMAKE_PROJECT_NAME flash_threadx_n657_FSBL)
project(${CMAKE_PROJECT_NAME})
enable_language(C ASM)

set(EXTMEM_ROOT
    "${CMAKE_CURRENT_LIST_DIR}/../../../STM32Cube_FW_N6_V1.0.0/Middlewares/ST/STM32_ExtMem_Manager")

add_executable(${CMAKE_PROJECT_NAME})
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -g3)

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    USE_HAL_DRIVER
    STM32N657xx
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    "Core/Inc"
    "../Drivers/SYS"
    "../Drivers/APS256"
    "../Drivers/BSP/NORFlash"
    "../Drivers/STM32N6xx_HAL_Driver/Inc"
    "../Drivers/STM32N6xx_HAL_Driver/Inc/Legacy"
    "../Drivers/CMSIS/Device/ST/STM32N6xx/Include"
    "../Drivers/CMSIS/Include"
    "${EXTMEM_ROOT}"
    "${EXTMEM_ROOT}/boot"
    "${EXTMEM_ROOT}/user"
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    "Startup/startup_stm32n657xx_fsbl.s"
    "Core/Src/system_stm32n6xx_fsbl.c"
    "Core/Src/main.c"
    "Core/Src/extmem_manager.c"
    "Core/Src/stm32n6xx_hal_msp.c"
    "Core/Src/stm32n6xx_it.c"
    "../Drivers/SYS/sys.c"
    "../Drivers/APS256/aps256xx.c"
    "../Drivers/BSP/NORFlash/norflash.c"
    "../Drivers/BSP/NORFlash/norflash_xspi.c"
    "../Drivers/BSP/NORFlash/norflash_mx25um25645g.c"
    "../Drivers/BSP/NORFlash/norflash_mx66u1g45g.c"
    "../Drivers/BSP/NORFlash/norflash_by25fq128el.c"
    "../Drivers/BSP/NORFlash/extmem_user_driver.c"
    "${EXTMEM_ROOT}/stm32_extmem.c"
    "${EXTMEM_ROOT}/boot/stm32_boot_xip.c"
    "${EXTMEM_ROOT}/user/stm32_user_driver.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_cortex.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_dma.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_dma_ex.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_exti.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_gpio.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pwr.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pwr_ex.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_rcc.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_rcc_ex.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_xspi.c"
)

target_link_libraries(${CMAKE_PROJECT_NAME} m)

set(BINARY_OUTPUT_DIR "${CMAKE_CURRENT_LIST_DIR}/../Binary")
set(FSBL_UNSIGNED_BIN "${BINARY_OUTPUT_DIR}/fsbl-unsigned.bin")
set(FSBL_TRUSTED_BIN "${BINARY_OUTPUT_DIR}/fsbl-trusted.bin")

find_program(STM32_SIGNING_TOOL
    NAMES STM32_SigningTool_CLI STM32_SigningTool_CLI.exe
    PATHS
        "C:/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin"
    NO_DEFAULT_PATH
)

add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${BINARY_OUTPUT_DIR}"
    COMMAND ${CMAKE_OBJCOPY} -O binary
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}> "${FSBL_UNSIGNED_BIN}"
    VERBATIM
)

if(STM32_SIGNING_TOOL)
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -f
                "${FSBL_TRUSTED_BIN}" "${BINARY_OUTPUT_DIR}/fsbl.hex"
        COMMAND "${STM32_SIGNING_TOOL}" -bin "${FSBL_UNSIGNED_BIN}"
                -nk -of 0x80000000 -t fsbl -o "${FSBL_TRUSTED_BIN}"
                -hv 2.3 -align -s -dump "${FSBL_TRUSTED_BIN}"
        COMMAND ${CMAKE_OBJCOPY} -I binary "${FSBL_TRUSTED_BIN}"
                --change-addresses 0x70000000 -O ihex
                "${BINARY_OUTPUT_DIR}/fsbl.hex"
        VERBATIM
    )
else()
    message(WARNING "STM32 Signing Tool not found; fsbl.hex will not be generated")
endif()


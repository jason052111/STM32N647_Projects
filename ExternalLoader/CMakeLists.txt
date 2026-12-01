cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(STM32_MCU_FLAGS "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse")
set(STM32_LINKER_SCRIPT STM32N657XX_extmemloader.ld)
set(STM32_LINKER_OPTION "-nostartfiles -Wl,-e,Reset_Handler")

set(CMAKE_PROJECT_NAME MX66U1G45G_N657_Custom)
project(${CMAKE_PROJECT_NAME})
enable_language(C)

add_executable(${CMAKE_PROJECT_NAME})
set_property(TARGET ${CMAKE_PROJECT_NAME} PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/${STM32_LINKER_SCRIPT}")

# Keep source-level symbols in the ELF used by the loader debug launch.
# Debug sections are not part of the RAM load image consumed by CubeProgrammer.
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -g3)

set(FW_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../STM32Cube_FW_N6_V1.0.0")
set(LOADER_ROOT "${FW_ROOT}/Middlewares/ST/STM32_ExtMem_Loader")

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    USE_HAL_DRIVER
    STM32N657xx
    STM32_EXTMEMLOADER_STM32CUBETARGET
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    "Core/Inc"
    "../FSBL/Core/Inc"
    "../Drivers/SYS"
    "../Drivers/BSP/NORFlash"
    "../Drivers/STM32N6xx_HAL_Driver/Inc"
    "../Drivers/STM32N6xx_HAL_Driver/Inc/Legacy"
    "../Drivers/CMSIS/Device/ST/STM32N6xx/Include"
    "../Drivers/CMSIS/Include"
    "${LOADER_ROOT}/core"
    "${LOADER_ROOT}/STM32Cube"
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    "Core/Src/extmemloader_init.c"
    "Core/Src/memory_wrapper.c"
    "Core/Src/stm32n6xx_hal_msp.c"
    "../FSBL/Core/Src/system_stm32n6xx_fsbl.c"
    "../Drivers/SYS/sys.c"
    "../Drivers/BSP/NORFlash/norflash.c"
    "../Drivers/BSP/NORFlash/norflash_xspi.c"
    "../Drivers/BSP/NORFlash/norflash_mx25um25645g.c"
    "../Drivers/BSP/NORFlash/norflash_mx66u1g45g.c"
    "../Drivers/BSP/NORFlash/norflash_by25fq128el.c"
    "${LOADER_ROOT}/core/systick_management.c"
    "${LOADER_ROOT}/STM32Cube/stm32_loader_api.c"
    "${LOADER_ROOT}/STM32Cube/stm32_device_info.c"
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

target_link_libraries(${CMAKE_PROJECT_NAME} c m gcc)

set(BINARY_OUTPUT_DIR "${CMAKE_CURRENT_LIST_DIR}/../Binary")
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${BINARY_OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            "${BINARY_OUTPUT_DIR}/MX66U1G45G_N657_Custom.stldr"
    VERBATIM
)

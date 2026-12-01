cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Compiler options
set(STM32_MCU_FLAGS  "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse " )

# Both presets use the original 991 generated models. Release executes the
# application from XSPI2; Debug still runs the application from RAM but reads
# the already-programmed model weights through the XSPI2 memory map.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(STM32_LINKER_SCRIPT STM32N657XX_ROMxspi2_RAMxspi1.ld)
else()
    set(STM32_LINKER_SCRIPT STM32N657XX_LRUN_RAMxspi1.ld)
endif()
set(APP_MODEL_SOURCES
    "../Model/Flash/fd.c"
    "../Model/Flash/faceid.c"
)
set(APP_MODEL_INCLUDE "../Model/Flash")
set(STM32_LINKER_OPTION "-Wl,-u,_printf_float")

# Set the project name
set(CMAKE_PROJECT_NAME vscode_test_Appli)
project(${CMAKE_PROJECT_NAME})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Include mx-generated
include("mx-generated.cmake")


# In order to use CMake for cross-compiling
set(CMAKE_CXX_COMPILER_FORCED "true")

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
    USE_THREADX
    TX_SINGLE_MODE_SECURE
    TX_INCLUDE_USER_DEFINE_FILE
    TX_EXECUTION_PROFILE_ENABLE
    LL_ATON_PLATFORM=LL_ATON_PLAT_STM32N6
    LL_ATON_OSAL=LL_ATON_OSAL_THREADX
    APP_HAS_PARALLEL_NETWORKS=0
    LL_ATON_SW_FALLBACK
    LL_ATON_DBG_BUFFER_INFO_EXCLUDED=1
    CMW_CAMERA_EXTERNAL_MSP
    USE_FULL_LL_DRIVER
    UX_INCLUDE_USER_DEFINE_FILE
    USBL_PACKET_PER_MICRO_FRAME=1
    $<$<CONFIG:Release>:APP_XIP_FROM_FLASH=1>
    $<$<CONFIG:Release>:MODEL_DIRECT_FLASH=1>
)

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    "../Drivers/SYS/"
    "../Drivers/RGBLCD/"
    "../Drivers/APS256/"
    "../Drivers/IMX335/"
    "../Drivers/BSP/BUS"
    "../Drivers/BSP/LCD"
    "../MW/STM32_MW_ISP/isp/Inc"
    "../MW/STM32_MW_ISP/evision/Inc"
    "../MW/STM32_MW_CAMERA"
    "../MW/STM32_MW_CAMERA/sensors"
    "../MW/STM32_MW_CAMERA/sensors/imx335"
    "STM32_MW_CAMERA"
    "../Utilities/lcd"
    "../Utilities/Fonts"
    "../MW/STM32_VISION_MODELS_PP/Inc"
    "../Drivers/CMSIS/DSP/Include"
    "../Drivers/BSP/NORFlash"
    "../MW/THREADX/common/inc"
    "../MW/THREADX/ports/cortex_m55/gnu/inc"
    "../MW/THREADX/utility/execution_profile_kit"
    "ThreadX/App"
    "${APP_MODEL_INCLUDE}"
    "../MW/AI/Inc"
    "../MW/AI/Npu/ll_aton"
    "../MW/AI/Npu/Devices/STM32N6xx"
    "../MW/UVC/Inc/usbx"
    "../MW/USBX/common/core/inc"
    "../MW/USBX/ports/generic/inc"
    "../MW/USBX/common/usbx_device_classes/inc"
    "../MW/USBX/common/usbx_stm32_device_controllers"
)

file(GLOB THREADX_COMMON_SOURCES CONFIGURE_DEPENDS
    "../MW/THREADX/common/src/*.c"
)

file(GLOB THREADX_PORT_SOURCES CONFIGURE_DEPENDS
    "../MW/THREADX/ports/cortex_m55/gnu/src/*.c"
    "../MW/THREADX/ports/cortex_m55/gnu/src/*.S"
)

file(GLOB USBX_SOURCES CONFIGURE_DEPENDS
    "../MW/USBX/common/core/src/ux_system_*.c"
    "../MW/USBX/common/core/src/ux_utility_*.c"
    "../MW/USBX/common/core/src/ux_device_*.c"
    "../MW/USBX/common/usbx_stm32_device_controllers/ux_dcd_stm32_*.c"
    "../MW/USBX/common/usbx_device_classes/src/ux_device_class_cdc_acm_*.c"
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    "../Drivers/SYS/sys.c"
    "../Drivers/RGBLCD/rgblcd.c"
    "../Drivers/APS256/aps256xx.c"
    "../Drivers/IMX335/imx335.c"
    "../MW/STM32_MW_CAMERA/cmw_camera.c"
    "../MW/STM32_MW_CAMERA/cmw_utils.c"
    "../MW/STM32_MW_CAMERA/sensors/cmw_imx335.c"
    "../MW/STM32_MW_CAMERA/sensors/imx335/imx335_reg.c"
    "../MW/STM32_MW_CAMERA/sensors/imx335/imx335.c"
    "../Drivers/BSP/BUS/bsp_bus.c"
    "../Drivers/BSP/LCD/bsp_lcd.c"
    "../Utilities/lcd/stm32_lcd.c"
    "../MW/STM32_MW_ISP/isp/Src/isp_algo.c"
    "../MW/STM32_MW_ISP/isp/Src/isp_cmd_parser.c"
    "../MW/STM32_MW_ISP/isp/Src/isp_core.c"
    "../MW/STM32_MW_ISP/isp/Src/isp_services.c"
    "../MW/STM32_MW_ISP/isp/Src/isp_tool_com.c"
    "../Drivers/BSP/NORFlash/norflash.c"
    "../Drivers/BSP/NORFlash/norflash_xspi.c"
    "../Drivers/BSP/NORFlash/norflash_mx25um25645g.c"
    "../Drivers/BSP/NORFlash/norflash_mx66u1g45g.c"
    "../Drivers/BSP/NORFlash/norflash_by25fq128el.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_cacheaxi.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_ramcfg.c"
    ${APP_MODEL_SOURCES}
    "Core/Src/centerface_postprocess.c"
    "Core/Src/app.c"
    "Core/Src/app_bqueue.c"
    "Core/Src/app_camera.c"
    "Core/Src/app_cpuload.c"
    "Core/Src/app_guest.c"
    "Core/Src/app_lcd.c"
    "Core/Src/app_postprocess_centerface.c"
    "Core/Src/app_usb_cdc.c"
    "Core/Src/face_gallery.c"
    "Core/Src/stm32_lcd_ex.c"
    "Core/Src/ux_device_descriptors.c"
    "../MW/AI/Npu/Devices/STM32N6xx/npu_cache.c"
    "../MW/AI/Npu/Devices/STM32N6xx/mcu_cache.c"
    "../MW/AI/Npu/ll_aton/ecloader.c"
    "../MW/AI/Npu/ll_aton/ll_aton.c"
    "../MW/AI/Npu/ll_aton/ll_aton_cipher.c"
    "../MW/AI/Npu/ll_aton/ll_aton_debug.c"
    "../MW/AI/Npu/ll_aton/ll_aton_lib.c"
    "../MW/AI/Npu/ll_aton/ll_aton_lib_sw_operators.c"
    "../MW/AI/Npu/ll_aton/ll_aton_osal_threadx.c"
    "../MW/AI/Npu/ll_aton/ll_aton_rt_main.c"
    "../MW/AI/Npu/ll_aton/ll_aton_runtime.c"
    "../MW/AI/Npu/ll_aton/ll_aton_stai_internal.c"
    "../MW/AI/Npu/ll_aton/ll_aton_util.c"
    "../MW/AI/Npu/ll_aton/ll_sw_float.c"
    "../MW/AI/Npu/ll_aton/ll_sw_integer.c"
    "Core/Src/stm32n6xx_hal_timebase_threadx.c"
    "../MW/THREADX/utility/execution_profile_kit/tx_execution_profile.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pcd.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_pcd_ex.c"
    "../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_ll_usb.c"
    ${USBX_SOURCES}
    "ThreadX/App/tx_initialize_low_level.S"
    ${THREADX_COMMON_SOURCES}
    ${THREADX_PORT_SOURCES}
)

# Link directories setup
set(EVISION_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/../MW/STM32_MW_ISP/evision/Lib")
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
    "${EVISION_LIB_DIR}"
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    # Add user defined libraries
    "${EVISION_LIB_DIR}/libn6-evision-awb_gcc.a"
    "${EVISION_LIB_DIR}/libn6-evision-st-ae_gcc.a"
    "${CMAKE_CURRENT_LIST_DIR}/../MW/AI/Lib/GCC/ARMCortexM55/NetworkRuntime1200_CM55_GCC.a"
    m
)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(BINARY_OUTPUT_DIR "${CMAKE_CURRENT_LIST_DIR}/../Binary")
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${BINARY_OUTPUT_DIR}"
        COMMAND ${CMAKE_OBJCOPY} -O binary
                $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                "${BINARY_OUTPUT_DIR}/appli.bin"
        COMMAND ${CMAKE_OBJCOPY} -I binary --change-addresses 0x70100400
                -O ihex "${BINARY_OUTPUT_DIR}/appli.bin"
                "${BINARY_OUTPUT_DIR}/appli.hex"
        COMMAND ${CMAKE_OBJCOPY} -I binary --change-addresses 0x70200000
                -O ihex "${CMAKE_CURRENT_LIST_DIR}/../Model/Flash/fd_data.xSPI2.bin"
                "${BINARY_OUTPUT_DIR}/network-data.hex"
        COMMAND ${CMAKE_OBJCOPY} -I binary --change-addresses 0x70D00000
                -O ihex "${CMAKE_CURRENT_LIST_DIR}/../Model/Flash/faceid_data.xSPI2.bin"
                "${BINARY_OUTPUT_DIR}/faceid-data.hex"
        VERBATIM
    )
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Validate that STM32CubeMX code is compatible with C standard
if((CMAKE_C_STANDARD EQUAL 90) OR (CMAKE_C_STANDARD EQUAL 99))
    message(ERROR "Generated code requires C11 or higher")
endif()










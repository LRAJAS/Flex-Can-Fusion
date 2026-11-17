# cmake/stm32cubef4.cmake
# STM32CubeF4 SDK Finder
#
# Input:  -DSTM32CUBEF4_PATH="C:/Users/lambe/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.3"
# Output: CMake target stm32cubef4_hal (STATIC)

if(NOT DEFINED STM32CUBEF4_PATH)
    message(FATAL_ERROR
        "\nSTM32CubeF4 SDK path not set.\n"
        "Add: -DSTM32CUBEF4_PATH=\"C:/Users/lambe/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.3\"\n")
endif()

if(NOT IS_DIRECTORY "${STM32CUBEF4_PATH}")
    message(FATAL_ERROR "STM32CUBEF4_PATH does not exist: ${STM32CUBEF4_PATH}")
endif()

set(_CMSIS_CORE  "${STM32CUBEF4_PATH}/Drivers/CMSIS/Core/Include")
set(_CMSIS_DEV   "${STM32CUBEF4_PATH}/Drivers/CMSIS/Device/ST/STM32F4xx/Include")
set(_CMSIS_SRC   "${STM32CUBEF4_PATH}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates")
set(_HAL_INC     "${STM32CUBEF4_PATH}/Drivers/STM32F4xx_HAL_Driver/Inc")
set(_HAL_SRC     "${STM32CUBEF4_PATH}/Drivers/STM32F4xx_HAL_Driver/Src")

# Validate the SDK structure
foreach(_f
    "${_CMSIS_CORE}/core_cm4.h"
    "${_CMSIS_DEV}/stm32f4xx.h"
    "${_HAL_INC}/stm32f4xx_hal.h")
    if(NOT EXISTS "${_f}")
        message(FATAL_ERROR
            "STM32CubeF4 SDK appears incomplete or path is wrong.\n"
            "Missing: ${_f}\n"
            "Check that STM32CUBEF4_PATH points to the top-level SDK folder "
            "(the one containing Drivers/ and Middlewares/).\n")
    endif()
endforeach()

message(STATUS "STM32CubeF4 SDK: ${STM32CUBEF4_PATH}")

# Only the HAL modules FlexCAN v0.1 actually uses
set(_HAL_SOURCES
    "${_HAL_SRC}/stm32f4xx_hal.c"
    "${_HAL_SRC}/stm32f4xx_hal_rcc.c"
    "${_HAL_SRC}/stm32f4xx_hal_rcc_ex.c"
    "${_HAL_SRC}/stm32f4xx_hal_flash.c"
    "${_HAL_SRC}/stm32f4xx_hal_flash_ex.c"
    "${_HAL_SRC}/stm32f4xx_hal_pwr.c"
    "${_HAL_SRC}/stm32f4xx_hal_pwr_ex.c"
    "${_HAL_SRC}/stm32f4xx_hal_gpio.c"
    "${_HAL_SRC}/stm32f4xx_hal_dma.c"
    "${_HAL_SRC}/stm32f4xx_hal_dma_ex.c"
    "${_HAL_SRC}/stm32f4xx_hal_spi.c"
    "${_HAL_SRC}/stm32f4xx_hal_i2c.c"
    "${_HAL_SRC}/stm32f4xx_hal_tim.c"
    "${_HAL_SRC}/stm32f4xx_hal_tim_ex.c"
    "${_HAL_SRC}/stm32f4xx_hal_uart.c"
    "${_HAL_SRC}/stm32f4xx_hal_cortex.c"
    "${_CMSIS_SRC}/system_stm32f4xx.c"
)

add_library(stm32cubef4_hal STATIC ${_HAL_SOURCES})

target_include_directories(stm32cubef4_hal PUBLIC
    ${_CMSIS_CORE}
    ${_CMSIS_DEV}
    ${_HAL_INC}
    ${_HAL_INC}/Legacy
    ${CMAKE_SOURCE_DIR}/hal/stm32f4    # finds stm32f4xx_hal_conf.h
)

target_compile_definitions(stm32cubef4_hal PUBLIC
    STM32F407xx
    USE_HAL_DRIVER
)

target_compile_options(stm32cubef4_hal PRIVATE
    -ffunction-sections
    -fdata-sections
    -Wno-unused-parameter
)

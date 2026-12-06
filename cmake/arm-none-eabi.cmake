# cmake/arm-none-eabi.cmake
# CMake Toolchain File — ARM Cortex-M4F (STM32F407)
#
# Usage:
#   cmake .. \
#     -DTARGET_PLATFORM=stm32f4 \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake \
#     -DTOOLCHAIN_PATH="C:/ST/STM32CubeIDE_1.19.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.win32_1.0.0.202411081344/tools/bin" \
#     -DSTM32CUBEF4_PATH="C:/Users/lambe/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.3"

set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_CROSSCOMPILING   TRUE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# ---------------------------------------------------------------------------
# Toolchain location
#
# TOOLCHAIN_PATH can be set on the cmake command line:
#   -DTOOLCHAIN_PATH="C:/ST/.../tools/bin"
#
# If not set, CMake assumes arm-none-eabi-gcc is already on PATH.
# ---------------------------------------------------------------------------
if(DEFINED TOOLCHAIN_PATH)
    set(_TC_PREFIX "${TOOLCHAIN_PATH}/arm-none-eabi-")
    message(STATUS "Toolchain path: ${TOOLCHAIN_PATH}")
else()
    set(_TC_PREFIX "arm-none-eabi-")
    message(STATUS "TOOLCHAIN_PATH not set — assuming arm-none-eabi-gcc is on PATH")
endif()

if(CMAKE_HOST_WIN32)
    set(_EXE ".exe")
else()
    set(_EXE "")
endif()

set(CMAKE_C_COMPILER    "${_TC_PREFIX}gcc${_EXE}")
set(CMAKE_CXX_COMPILER  "${_TC_PREFIX}g++${_EXE}")
set(CMAKE_ASM_COMPILER  "${_TC_PREFIX}gcc${_EXE}")
set(CMAKE_OBJCOPY       "${_TC_PREFIX}objcopy${_EXE}" CACHE FILEPATH "")
set(CMAKE_OBJDUMP       "${_TC_PREFIX}objdump${_EXE}" CACHE FILEPATH "")
set(CMAKE_SIZE          "${_TC_PREFIX}size${_EXE}"    CACHE FILEPATH "")
set(CMAKE_AR            "${_TC_PREFIX}ar${_EXE}"      CACHE FILEPATH "")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# ---------------------------------------------------------------------------
# Cortex-M4F with hardware FPU
# ---------------------------------------------------------------------------
set(_CPU_FLAGS
    -mcpu=cortex-m4
    -mthumb
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard
)

set(_COMMON_FLAGS
    ${_CPU_FLAGS}
    -ffunction-sections
    -fdata-sections
    -fno-common
    -Wall
    -Wextra
)

string(REPLACE ";" " " _COMMON_FLAGS_STR "${_COMMON_FLAGS}")

set(CMAKE_C_FLAGS   "${_COMMON_FLAGS_STR}"                        CACHE STRING "")
set(CMAKE_ASM_FLAGS "${_COMMON_FLAGS_STR} -x assembler-with-cpp" CACHE STRING "")

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3" CACHE STRING "")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g0" CACHE STRING "")

set(CMAKE_EXE_LINKER_FLAGS
    "${_COMMON_FLAGS_STR} -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--print-memory-usage"
    CACHE STRING "")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

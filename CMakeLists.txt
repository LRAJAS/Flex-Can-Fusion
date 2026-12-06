cmake_minimum_required(VERSION 3.20)
project(FlexCAN C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT DEFINED TARGET_PLATFORM)
    set(TARGET_PLATFORM "host" CACHE STRING "host | stm32f4")
endif()
message(STATUS "TARGET_PLATFORM = ${TARGET_PLATFORM}")

# ============================================================================
# flexcan_core — pure C11, no hardware dependency
# ============================================================================

add_library(flexcan_core STATIC
    core/can_stack/can_frame.c
    core/can_stack/can_error.c
    core/can_stack/can_timing.c
)

target_include_directories(flexcan_core PUBLIC
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

target_compile_options(flexcan_core PRIVATE
    -Wall -Wextra -Werror -ffunction-sections -fdata-sections
)

# ============================================================================
# HOST — unit tests only
# ============================================================================

if(TARGET_PLATFORM STREQUAL "host")

    enable_testing()

    add_executable(test_can_frame
        tests/unit/test_can_frame.c
        core/can_stack/can_error.c
        core/can_stack/can_timing.c
    )

    target_include_directories(test_can_frame PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
    )

    target_compile_options(test_can_frame PRIVATE -Wall -Wextra -Werror)

    add_test(NAME core_unit_tests COMMAND test_can_frame)

# ============================================================================
# STM32F4 — library targets
# ============================================================================

elseif(TARGET_PLATFORM STREQUAL "stm32f4")

    include(cmake/stm32cubef4.cmake)

    add_library(flexcan_hal_stm32f4 STATIC
        hal/stm32f4/stm32f4_spi.c
        hal/stm32f4/stm32_i2c.c
    )
    target_include_directories(flexcan_hal_stm32f4 PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
    )
    target_link_libraries(flexcan_hal_stm32f4 PUBLIC stm32cubef4_hal)

    add_library(flexcan_controllers STATIC
        controllers/mcp2515/mcp2515.c
    )
    target_include_directories(flexcan_controllers PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
    )
    target_link_libraries(flexcan_controllers PUBLIC flexcan_core flexcan_hal_stm32f4)

    add_library(flexcan INTERFACE)
    target_link_libraries(flexcan INTERFACE
        flexcan_core flexcan_hal_stm32f4 flexcan_controllers
    )

    # M3 Smoke Test Firmware Target
    add_executable(m3_smoke_test
        examples/m3_smoke_test/main.c
        cmake/startup_stm32f407xx.s
    )
    set_target_properties(m3_smoke_test PROPERTIES SUFFIX ".elf")
    target_include_directories(m3_smoke_test PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
    )
    target_link_libraries(m3_smoke_test PRIVATE flexcan)
    target_link_options(m3_smoke_test PRIVATE
        -T${CMAKE_SOURCE_DIR}/cmake/stm32f407.ld
        -Wl,-Map=${CMAKE_BINARY_DIR}/m3_smoke_test.map
    )

    # Post-build: generate .bin and .hex
    add_custom_command(TARGET m3_smoke_test POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:m3_smoke_test> ${CMAKE_BINARY_DIR}/m3_smoke_test.bin
        COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:m3_smoke_test> ${CMAKE_BINARY_DIR}/m3_smoke_test.hex
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:m3_smoke_test>
        COMMENT "Generating .bin and .hex firmware images"
    )

else()
    message(FATAL_ERROR "Unknown TARGET_PLATFORM: ${TARGET_PLATFORM}. Use host or stm32f4.")
endif()

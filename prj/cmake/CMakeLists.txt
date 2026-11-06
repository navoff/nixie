cmake_minimum_required(VERSION 3.20)

project(nixie
  DESCRIPTION "Nixie retro clock STM32F100 firmware"
  LANGUAGES C ASM
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile commands" FORCE)

# Project root (two levels up from prj/cmake)
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ----------------------------------------------------------------------
# Languages / standards
# ----------------------------------------------------------------------
enable_language(ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} -x assembler-with-cpp")

# ----------------------------------------------------------------------
# Global compile definitions (CPU/FPU/ABI live in the toolchain file)
# ----------------------------------------------------------------------
# The board has no HSE crystal: the core runs from HSI 8 MHz
# (SYSCLK_FREQ_* is left undefined in system_stm32f10x.c).
# HSE_VALUE is required by hal and StdPeriph but is not used at run time.
add_compile_definitions(
  ${MCU_FAMILY}
  HSE_VALUE=8000000
  HW_TYPE=${HW_TYPE}
)

# Firmware version string stored in fw_info; passed by CI as -DFW_VERSION=<string>.
# Without it config.h falls back to "undefined".
if(DEFINED FW_VERSION)
  add_compile_definitions(FW_VERSION="${FW_VERSION}")
endif()

# hal_lib and std_periph_lib set -ffunction-sections -fdata-sections themselves
set(COMMON_FLAGS
  -Wall -Wextra -Werror
  -ffunction-sections -fdata-sections
  -fno-common
  -fmessage-length=0
)

set(CONFIG_FLAGS
  $<$<CONFIG:Debug>:-Og -g3 -DDEBUG>
  $<$<CONFIG:Release>:-O2 -DRELEASE>
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)

# ----------------------------------------------------------------------
# HAL configuration (consumed by src/hal/CMakeLists.txt)
# ----------------------------------------------------------------------
# hal includes "config.h" and "nvram_settings.h" from the application
set(HAL_INCLUDES
  ${PROJECT_ROOT}/src/application/configs
  ${PROJECT_ROOT}/src/application
)

# NVRAM lives in internal flash (FEATURE_ENABLE_INT_NVRAM in config_retro_clock_rev002.h)
set(HAL_NVRAM_INT_FLASH_ENABLE ON)
set(HAL_NVRAM_EXT_FLASH_ENABLE OFF)

# ----------------------------------------------------------------------
# Sources
# ----------------------------------------------------------------------
set(APP_SOURCES
  ${PROJECT_ROOT}/src/application/main.c
  ${PROJECT_ROOT}/src/application/backleds.c
  ${PROJECT_ROOT}/src/application/backlight.c
  ${PROJECT_ROOT}/src/application/bluetooth.c
  ${PROJECT_ROOT}/src/application/bluetooth_uart.c
  ${PROJECT_ROOT}/src/application/btns.c
  ${PROJECT_ROOT}/src/application/clock_app.c
  ${PROJECT_ROOT}/src/application/leds.c
  ${PROJECT_ROOT}/src/application/nvram_settings.c
  ${PROJECT_ROOT}/src/application/pwm.c
  ${PROJECT_ROOT}/src/application/tube.c
)

if(MCU_FAMILY STREQUAL "STM32F1XX")
  set(MCU_SYSTEM_SOURCES
    ${PROJECT_ROOT}/src/system/stm32f1xx/stm32f10x_it.c
    ${PROJECT_ROOT}/src/system/stm32f1xx/system_stm32f10x.c
    ${PROJECT_ROOT}/src/system/stm32f1xx/startup_stm32f100c6tx.s
  )

  list(APPEND INCLUDE_DIRS
    ${PROJECT_ROOT}/src/system/stm32f1xx
  )

  set(LINKER_SCRIPT "${PROJECT_ROOT}/src/system/stm32f1xx/stm32f100c6.ld")

  set(STD_PERIPH_DEFINITIONS
    STM32F10X_LD_VL
  )
else()
  message(FATAL_ERROR "Unknown MCU_FAMILY: ${MCU_FAMILY}")
endif()

list(APPEND INCLUDE_DIRS
  ${PROJECT_ROOT}/src/application
  ${PROJECT_ROOT}/src/application/configs
)

add_subdirectory(${PROJECT_ROOT}/src/hal hal_build)

# ----------------------------------------------------------------------
# Target
# ----------------------------------------------------------------------
set(TARGET_NAME firmware)
set(OUTPUT_BASENAME "${PROJECT_NAME}")

add_executable(${TARGET_NAME} ${APP_SOURCES} ${MCU_SYSTEM_SOURCES})
set_target_properties(${TARGET_NAME} PROPERTIES OUTPUT_NAME "${OUTPUT_BASENAME}")

target_include_directories(${TARGET_NAME} PRIVATE ${INCLUDE_DIRS})
target_compile_options(${TARGET_NAME} PRIVATE ${COMMON_FLAGS} ${CONFIG_FLAGS})

target_link_libraries(${TARGET_NAME} PRIVATE hal_lib)

target_link_options(${TARGET_NAME} PRIVATE
  -T${LINKER_SCRIPT}
  -Wl,-Map=${OUTPUT_BASENAME}.map,--cref
  -Wl,--gc-sections
  -Wl,--undefined=fw_info
  -Wl,--start-group
  -lc -lm
  -Wl,--end-group
  -Wl,--print-memory-usage
)

# ----------------------------------------------------------------------
# Post-build: size / hex / bin
# ----------------------------------------------------------------------
find_program(CMAKE_SIZE    arm-none-eabi-size REQUIRED)
find_program(CMAKE_OBJCOPY arm-none-eabi-objcopy REQUIRED)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# The image ends with the 128-byte fw_info structure whose last field is the CRC-32 of
# everything before it. The CRC is stamped into the .bin by hal's add_crc.py, then the
# stamped structure is copied back into the ELF (.fw_info section) so that the ELF used
# for flashing and debugging and the .hex made from it carry the same CRC as the .bin.
set(OUTPUT_BIN ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${OUTPUT_BASENAME}.bin)
set(OUTPUT_HEX ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${OUTPUT_BASENAME}.hex)
set(FW_INFO_BIN ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${OUTPUT_BASENAME}.fw_info.bin)

add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${TARGET_NAME}>
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET_NAME}> ${OUTPUT_BIN}
  COMMAND ${Python3_EXECUTABLE} ${PROJECT_ROOT}/src/hal/version/add_crc.py ${OUTPUT_BIN}
  COMMAND ${Python3_EXECUTABLE} -c
          "import sys; open(sys.argv[2], 'wb').write(open(sys.argv[1], 'rb').read()[-128:])"
          ${OUTPUT_BIN} ${FW_INFO_BIN}
  COMMAND ${CMAKE_OBJCOPY} --update-section .fw_info=${FW_INFO_BIN} $<TARGET_FILE:${TARGET_NAME}>
  COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${TARGET_NAME}> ${OUTPUT_HEX}
  BYPRODUCTS ${OUTPUT_BIN} ${OUTPUT_HEX} ${FW_INFO_BIN}
  COMMENT "Size/BIN/CRC/HEX for $<TARGET_FILE:${TARGET_NAME}>"
  VERBATIM
)

message(STATUS "")
message(STATUS "Build summary:")
message(STATUS "  MCU Family:        ${MCU_FAMILY}")
message(STATUS "  HW type:           ${HW_TYPE}")
message(STATUS "  Available configs: ${CMAKE_CONFIGURATION_TYPES}")
message(STATUS "  Linker Script:     ${LINKER_SCRIPT}")
message(STATUS "")

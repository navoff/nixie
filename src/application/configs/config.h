#pragma once

/**
 * @file config.h
 * @brief Project configuration: board selection, firmware identity, HAL options.
 */

/**
 * @defgroup HW_TYPE_LIST
 * Board (hardware) type identifiers.
 * @{
 */
/// Board revision rev002. The value is stored in fw_info, keep it stable.
#define HW_TYPE__RETRO_CLOCK_REV002 1
/** @} */

// The board type comes from the CMake preset (prj/cmake/CMakePresets.json) as -DHW_TYPE=...
#if !defined(HW_TYPE)
  #error HW_TYPE must be defined by the build
#endif

#if defined(DEBUG)
  #define HAL_ASSERT_ENABLE 1
#elif defined(RELEASE)
  #define HAL_ASSERT_ENABLE 0
#else
  #error Define DEBUG or RELEASE for this build
#endif

#define PLATFORM_TYPE "nixie"

/// Firmware version string for fw_info, passed by the build as -DFW_VERSION=<string>
#if !defined(FW_VERSION)
  #define FW_VERSION "undefined"
#endif

#if (HW_TYPE == HW_TYPE__RETRO_CLOCK_REV002)
  #include "config_retro_clock_rev002.h"
  #include "stm32f10x.h"

#else
  #error Unknown HW_TYPE
#endif

/// Time format of the rtc driver: the application works with BCD digits
#define FEATURE_ENABLE_RTC_BCD_FORMAT 1
#define FEATURE_ENABLE_RTC_UINT_FORMAT 0

/// CRC algorithm for NVRAM
#define NVRAM_CHECKSUM_CRC_ALG CHECKSUM_CRC_ALG_FAST

#include "utils/hal_config.h"

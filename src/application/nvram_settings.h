#pragma once

/**
 * @file nvram_settings.h
 * @brief Device settings stored in NVRAM (see hal nvram).
 */

#include <stdint.h>

#include "utils/errors.h"

/// NVRAM settings version
#define NVRAM_SETTINGS_VERSION 1

#pragma pack(push, 1)

/// Device settings structure.
/// New fields must be added at the end.
/// Bump NVRAM_SETTINGS_VERSION when the layout changes.
typedef struct
{
  /// backlight_effect_idx_t
  uint8_t backlight_effect_idx;
  /// tube_dot_mode_t
  uint8_t tube_dot_mode;
} nvram_settings_t;

#pragma pack(pop)

error_t nvram_settings_init(void);
void nvram_settings_process(void);
void nvram_settings_set_default(void);

extern const nvram_settings_t nvram_settings_default;

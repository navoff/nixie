#pragma once

/**
 * @file backlight.h
 * @brief Backlight effects: sequences of backlight LED patterns.
 */

/**
 * @brief Backlight effects in switching order.
 * @note The index is stored in NVRAM (nvram_settings_t::backlight_effect_idx): append new
 *       effects at the end and do not reorder.
 */
typedef enum
{
  BACKLIGHT_EFFECT__OFF = 0,
  BACKLIGHT_EFFECT__REVERSE = 1,
  BACKLIGHT_EFFECT__RUN = 2,
  BACKLIGHT_EFFECT__MAX_MIN = 3,
  BACKLIGHT_EFFECT__MIN = 4,
  BACKLIGHT_EFFECT__AMOUNT,
} backlight_effect_idx_t;

#define BACKLIGHT_EFFECT_IDX__DEFAULT BACKLIGHT_EFFECT__REVERSE

void backlight_init(void);
void backlight_process(void);

void backlight_set_next_effect(void);

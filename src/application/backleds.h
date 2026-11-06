#pragma once

/**
 * @file backleds.h
 * @brief Backlight LEDs: on/off and soft pulse via the PWM timer.
 */

#include <stdint.h>

/// Mask that selects every backlight LED
#define BACKLEDS_ALL_MSK 0xFF

void backleds_init(void);
void backleds_off(uint8_t msk);
void backleds_on(uint8_t msk);
void backleds_start_pulse(uint8_t msk);
void backleds_set_pwm_inc(int8_t dull_inc, int8_t bright_inc);

#pragma once

/**
 * @file pwm.h
 * @brief Software PWM ramp for smooth LED on/off.
 */

#include <stdbool.h>
#include <stdint.h>

/// Maximum PWM counter value
#define PWM_CNT_MAX 1000

/// Minimum number of counter ticks the LED is on
#define PWM_ON_MIN 100
/// Maximum number of counter ticks the LED is on
#define PWM_ON_MAX 900

/// Number of counter periods before the duty cycle is changed
#define PWM_REPETITION 1

/// Duty cycle from which the bright range (and bright_inc) starts
#define PWM_FAST_CNT_THRESHOLD 600

typedef struct
{
  /// Requests from the main loop, served in pwm_process() from the timer interrupt
  volatile bool on_req;
  volatile bool start_pulse_req;
  volatile bool off_req;
  enum
  {
    /// Waiting for a command
    PWM_ST__WAIT,
    /// Smooth LED turn-on in progress
    PWM_ST__ON,
    /// Smooth LED turn-off in progress
    PWM_ST__OFF,
  } state;
  int16_t cmp;
  int16_t repetition_cnt;

  /// Duty cycle step in the dim range
  int8_t dull_inc;

  /// Duty cycle step in the bright range
  int8_t bright_inc;

  /// Channel index passed to the callbacks
  uint8_t channel;
  void (*led_on)(uint8_t channel);
  void (*led_off)(uint8_t channel);
  void (*set_hw_ccr)(uint8_t channel, uint16_t cmp);
} pwm_t;

void pwm_init(pwm_t *pwm, uint8_t channel, void (*led_on)(uint8_t channel),
              void (*led_off)(uint8_t channel), void (*set_hw_ccr)(uint8_t channel, uint16_t cmp));
void pwm_process(pwm_t *pwm);

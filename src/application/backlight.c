/**
 * @file backlight.c
 * @brief Backlight effects: sequences of backlight LED patterns.
 */

#include <stdbool.h>
#include <stddef.h>

#include "backleds.h"
#include "config.h"
#include "nvram.h"
#include "tick_timer.h"
#include "utils/macros.h"

#include "backlight.h"

/// Pause with the LEDs off when switching to another effect, [ms]
#define BACKLIGHT_EFFECT_CHANGE_PAUSE 100

/// One step of an effect: LEDs to pulse and the time until the next step
typedef struct
{
  /// LEDs that start a pulse, bit i = LED i
  uint8_t msk;
  /// Step duration, [ms]
  uint16_t duration;
} backlight_effect_state_t;

typedef struct
{
  /// Steps, repeated in a loop; NULL with len 0 for "LEDs off"
  const backlight_effect_state_t *state;
  uint8_t len;
  /// PWM steps for the dim and bright parts of a pulse, see pwm_t
  int8_t pwm_dull_inc;
  int8_t pwm_bright_inc;
} backlight_effect_t;

#define BACKLIGHT_EFFECT_STATES(states) .state = (states), .len = ARRAY_SIZE(states)

// clang-format off
static const backlight_effect_state_t backlight_effect__max_min[] = {
    { .msk = 0x0F, .duration = 15000, },
};

static const backlight_effect_state_t backlight_effect__run[] = {
    { .msk = 0x01, .duration = 250, },
    { .msk = 0x02, .duration = 250, },
    { .msk = 0x04, .duration = 250, },
    { .msk = 0x08, .duration = 250, },
    { .msk = 0x00, .duration = 2000, },
};

static const backlight_effect_state_t backlight_effect__reverse[] = {
    { .msk = 0x08, .duration = 250, },
    { .msk = 0x04, .duration = 250, },
    { .msk = 0x02, .duration = 250, },
    { .msk = 0x01, .duration = 250, },
    { .msk = 0x00, .duration = 1000, },
    { .msk = 0x01, .duration = 250, },
    { .msk = 0x02, .duration = 250, },
    { .msk = 0x04, .duration = 250, },
    { .msk = 0x08, .duration = 250, },
    { .msk = 0x00, .duration = 1000, },
};

static const backlight_effect_state_t backlight_effect__min[] = {
    { .msk = 0x00, .duration = 5000, },
};

static const backlight_effect_t backlight_effects[] = {
    [BACKLIGHT_EFFECT__OFF] =     { .state = NULL, .len = 0, },
    [BACKLIGHT_EFFECT__REVERSE] = { BACKLIGHT_EFFECT_STATES(backlight_effect__reverse), .pwm_dull_inc = 10, .pwm_bright_inc = 20, },
    [BACKLIGHT_EFFECT__RUN] =     { BACKLIGHT_EFFECT_STATES(backlight_effect__run),     .pwm_dull_inc = 10, .pwm_bright_inc = 20, },
    [BACKLIGHT_EFFECT__MAX_MIN] = { BACKLIGHT_EFFECT_STATES(backlight_effect__max_min), .pwm_dull_inc = 1,  .pwm_bright_inc = 3,  },
    [BACKLIGHT_EFFECT__MIN] =     { BACKLIGHT_EFFECT_STATES(backlight_effect__min),     .pwm_dull_inc = 1,  .pwm_bright_inc = 1,  },
};
// clang-format on
_Static_assert(ARRAY_SIZE(backlight_effects) == BACKLIGHT_EFFECT__AMOUNT,
               "backlight_effects must list every backlight_effect_idx_t");

static struct
{
  enum
  {
    BACKLIGHT_ST__PAUSE,
    BACKLIGHT_ST__PLAY_EFFECT,
  } state;
  bool next_effect_req;
  uint32_t timestamp;
  uint8_t effect_state_idx;
  uint16_t effect_state_duration;
  uint8_t current_effect_idx;
  const backlight_effect_t *current_effect;
} backlight;

static void backlight_apply_current_effect(void);

void backlight_init(void)
{
  NVRAM_SETTINGS_READ_FIELD(backlight_effect_idx, &backlight.current_effect_idx);
  if (backlight.current_effect_idx >= BACKLIGHT_EFFECT__AMOUNT)
  {
    backlight.current_effect_idx = BACKLIGHT_EFFECT_IDX__DEFAULT;
  }

  backlight.next_effect_req = false;
  backlight.state = BACKLIGHT_ST__PLAY_EFFECT;
  backlight_apply_current_effect();
}

void backlight_process(void)
{
  switch (backlight.state)
  {
    case BACKLIGHT_ST__PAUSE:
      if (CHECK_TIMER(backlight.timestamp, BACKLIGHT_EFFECT_CHANGE_PAUSE))
      {
        backlight_apply_current_effect();

        backlight.state = BACKLIGHT_ST__PLAY_EFFECT;
      }
      break;

    case BACKLIGHT_ST__PLAY_EFFECT:
      // switch to the next effect if requested
      if (backlight.next_effect_req)
      {
        backlight.next_effect_req = false;

        backleds_off(BACKLEDS_ALL_MSK);

        backlight.current_effect_idx++;
        if (backlight.current_effect_idx >= BACKLIGHT_EFFECT__AMOUNT)
        {
          backlight.current_effect_idx = 0;
        }
        NVRAM_SETTINGS_WRITE_FIELD(backlight_effect_idx, &backlight.current_effect_idx);

        START_TIMER(backlight.timestamp);
        backlight.state = BACKLIGHT_ST__PAUSE;
        break;
      }

      if (backlight.current_effect->len != 0)
      {
        if (CHECK_TIMER(backlight.timestamp, backlight.effect_state_duration))
        {
          START_TIMER(backlight.timestamp);

          // advance to the next step of the effect
          backlight.effect_state_idx++;
          if (backlight.effect_state_idx >= backlight.current_effect->len)
          {
            backlight.effect_state_idx = 0;
          }

          // apply the current step and set its duration
          backleds_start_pulse(backlight.current_effect->state[backlight.effect_state_idx].msk);
          backlight.effect_state_duration =
              backlight.current_effect->state[backlight.effect_state_idx].duration;
        }
      }
      break;
  }
}

void backlight_set_next_effect(void)
{
  backlight.next_effect_req = true;
}

static void backlight_apply_current_effect(void)
{
  backlight.current_effect = &backlight_effects[backlight.current_effect_idx];
  // zero duration and an index that wraps to 0 make the next backlight_process() start step 0
  backlight.effect_state_duration = 0;
  backlight.effect_state_idx = UINT8_MAX;

  if (backlight.current_effect->len != 0)
  {
    backleds_set_pwm_inc(backlight.current_effect->pwm_dull_inc,
                         backlight.current_effect->pwm_bright_inc);
    backleds_on(BACKLEDS_ALL_MSK);

    START_TIMER(backlight.timestamp);
  }
}

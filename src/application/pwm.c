/**
 * @file pwm.c
 * @brief Software PWM ramp for smooth LED on/off.
 */

#include "pwm.h"
#include "config.h"

void pwm_init(pwm_t *pwm, uint8_t channel, void (*led_on)(uint8_t channel),
              void (*led_off)(uint8_t channel), void (*set_hw_ccr)(uint8_t channel, uint16_t cmp))
{
  pwm->channel = channel;
  pwm->led_on = led_on;
  pwm->led_off = led_off;
  pwm->set_hw_ccr = set_hw_ccr;
  pwm->dull_inc = 1;
  pwm->bright_inc = 1;
  pwm->state = PWM_ST__WAIT;
}

void pwm_process(pwm_t *pwm)
{
  if (pwm->on_req)
  {
    pwm->on_req = false;

    pwm->cmp = PWM_ON_MIN + 1;
    pwm->set_hw_ccr(pwm->channel, pwm->cmp);
    pwm->repetition_cnt = 0;
  }

  if (pwm->start_pulse_req)
  {
    pwm->start_pulse_req = false;

    pwm->state = PWM_ST__ON;
  }

  if (pwm->off_req)
  {
    pwm->off_req = false;

    pwm->cmp = 0;
    pwm->led_off(pwm->channel);
    pwm->state = PWM_ST__WAIT;
  }

  pwm->repetition_cnt++;
  if (pwm->repetition_cnt >= PWM_REPETITION)
  {
    pwm->repetition_cnt = 0;
    int16_t inc = pwm->dull_inc;
    if (pwm->cmp >= PWM_FAST_CNT_THRESHOLD)
    {
      inc = pwm->bright_inc;
    }

    if (pwm->state == PWM_ST__ON)
    {
      pwm->cmp += inc;
      if (pwm->cmp >= PWM_ON_MAX)
      {
        pwm->cmp = PWM_ON_MAX;
        pwm->state = PWM_ST__OFF;
      }
      pwm->set_hw_ccr(pwm->channel, pwm->cmp);
    }
    else if (pwm->state == PWM_ST__OFF)
    {
      pwm->cmp -= inc;
      if (pwm->cmp <= PWM_ON_MIN)
      {
        pwm->cmp = PWM_ON_MIN;
        pwm->state = PWM_ST__WAIT;
      }
      pwm->set_hw_ccr(pwm->channel, pwm->cmp);
    }
  }

  if (pwm->cmp != 0)
  {
    pwm->led_on(pwm->channel);
  }
}

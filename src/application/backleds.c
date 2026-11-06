/**
 * @file backleds.c
 * @brief Backlight LEDs: on/off and soft pulse via the PWM timer.
 *
 * PWM is done in software: the timer update interrupt turns every lit LED on and runs the ramps,
 * the compare interrupt of the LED's channel turns it off. The timer drives no pins itself.
 */

#include "config.h"

#include "gpio.h"
#include "pwm.h"
#include "utils/macros.h"

#include "backleds.h"

/// Timer that paces the software PWM, one compare channel per LED
#define BACKLEDS_TIMER TIM2
#define BACKLEDS_TIMER_RCC RCC_APB1Periph_TIM2
#define BACKLEDS_TIMER_IRQN TIM2_IRQn
#define BACKLEDS_TIMER_IRQ_HANDLER TIM2_IRQHandler

#define BACKLEDS_TIMER_ENABLE() BACKLEDS_TIMER->CR1 |= TIM_CR1_CEN
#define BACKLEDS_TIMER_DISABLE() BACKLEDS_TIMER->CR1 &= ~TIM_CR1_CEN

/// Timer counter clock: one tick is 10 us. With PWM_CNT_MAX the PWM period is about 10 ms.
#define BACKLEDS_PWM_FREQ 100000

typedef struct
{
  uint8_t gpio_idx;
  uint8_t pin_idx;
  /// Compare register of the channel
  volatile uint16_t *ccr;
  /// Compare interrupt enable bit
  uint16_t cc_it;
  /// Compare interrupt flag
  uint16_t cc_flag;
} backled_hw_t;

static const backled_hw_t backled_hw[] = {
    {BACKLED0_GPIO_IDX, BACKLED0_PIN_IDX, &BACKLEDS_TIMER->CCR1, TIM_IT_CC1, TIM_SR_CC1IF},
    {BACKLED1_GPIO_IDX, BACKLED1_PIN_IDX, &BACKLEDS_TIMER->CCR2, TIM_IT_CC2, TIM_SR_CC2IF},
    {BACKLED2_GPIO_IDX, BACKLED2_PIN_IDX, &BACKLEDS_TIMER->CCR3, TIM_IT_CC3, TIM_SR_CC3IF},
    {BACKLED3_GPIO_IDX, BACKLED3_PIN_IDX, &BACKLEDS_TIMER->CCR4, TIM_IT_CC4, TIM_SR_CC4IF},
};
_Static_assert(ARRAY_SIZE(backled_hw) == BACKLED_AMOUNT,
               "backled_hw must list BACKLED_AMOUNT LEDs, one timer channel each");

static void backleds_timer_init(void);

static pwm_t pwm[BACKLED_AMOUNT];

static void backled_on(uint8_t idx)
{
  gpio_pin_cmd(backled_hw[idx].gpio_idx, backled_hw[idx].pin_idx, true);
}

static void backled_off(uint8_t idx)
{
  gpio_pin_cmd(backled_hw[idx].gpio_idx, backled_hw[idx].pin_idx, false);
}

static void backled_set_ccr(uint8_t idx, uint16_t cmp)
{
  *backled_hw[idx].ccr = cmp;
}

void backleds_init(void)
{
  gpio_rcc_cmd(0, true);
  gpio_rcc_cmd(1, true);

  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    gpio_pin_set_mode(backled_hw[i].gpio_idx, backled_hw[i].pin_idx, GPIO_MODE_OUTPUT_PP);
  }

  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    backled_off(i);
  }

  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    pwm_init(&pwm[i], i, backled_on, backled_off, backled_set_ccr);
  }

  backleds_timer_init();
}

void backleds_off(uint8_t msk)
{
  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    if (msk & (1 << i))
    {
      pwm[i].off_req = true;
    }
  }
}

void backleds_on(uint8_t msk)
{
  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    if (msk & (1 << i))
    {
      pwm[i].on_req = true;
    }
  }
}

void backleds_start_pulse(uint8_t msk)
{
  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    if (msk & (1 << i))
    {
      pwm[i].start_pulse_req = true;
    }
  }
}

void backleds_set_pwm_inc(int8_t dull_inc, int8_t bright_inc)
{
  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    pwm[i].dull_inc = dull_inc;
    pwm[i].bright_inc = bright_inc;
  }
}

static void backleds_timer_init(void)
{
  RCC_APB1PeriphClockCmd(BACKLEDS_TIMER_RCC, ENABLE);

  NVIC_InitTypeDef NVIC_InitStructure;
  NVIC_InitStructure.NVIC_IRQChannel = BACKLEDS_TIMER_IRQN;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
  NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&NVIC_InitStructure);

  TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;

  TIM_TimeBaseStructure.TIM_Period = PWM_CNT_MAX;
  TIM_TimeBaseStructure.TIM_Prescaler = (SystemCoreClock / BACKLEDS_PWM_FREQ) - 1;
  TIM_TimeBaseStructure.TIM_ClockDivision = 0;
  TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;

  TIM_TimeBaseInit(BACKLEDS_TIMER, &TIM_TimeBaseStructure);

  uint16_t TIM_IT = TIM_IT_Update;
  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    TIM_IT |= backled_hw[i].cc_it;
  }
  TIM_ITConfig(BACKLEDS_TIMER, TIM_IT, ENABLE);

  BACKLEDS_TIMER_ENABLE();
}

// The counter is stopped while the handler runs: the LEDs are switched on one by one in
// pwm_process(), and with the counter running the later ones would lose that time from their on
// time, which is noticeable at low brightness. The PWM period grows by the handler time, under 1%.
void BACKLEDS_TIMER_IRQ_HANDLER(void)
{
  BACKLEDS_TIMER_DISABLE();

  if (BACKLEDS_TIMER->SR & TIM_SR_UIF)
  {
    BACKLEDS_TIMER->SR = (uint16_t)~TIM_SR_UIF;

    for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
    {
      pwm_process(&pwm[i]);
    }
  }

  for (uint8_t i = 0; i < BACKLED_AMOUNT; i++)
  {
    if (BACKLEDS_TIMER->SR & backled_hw[i].cc_flag)
    {
      BACKLEDS_TIMER->SR = (uint16_t)~backled_hw[i].cc_flag;

      backled_off(i);
    }
  }

  BACKLEDS_TIMER_ENABLE();
}

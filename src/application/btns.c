/**
 * @file btns.c
 * @brief Buttons: debouncing, click and long press events.
 */

#include "config.h"

#include <stdbool.h>

#include "gpio.h"
#include "tick_timer.h"
#include "utils/macros.h"

#include "btns.h"

/// Number of equal consecutive samples (one per btns_process() call) that change the state
#define BTN_CHANGE_STATE_IDX_THRESHOLD 10
/// Press duration that makes a long press, [ms]
#define BTN_LONGPRESS_DURATION 1000

typedef struct
{
  uint8_t gpio_idx;
  uint8_t pin_idx;
} btn_pin_t;

typedef struct
{
  /// Element of btn_pins
  const btn_pin_t *pin;
  uint8_t input_state_idx;
  bool is_pressed;
  bool is_long_press;
  uint8_t idx;
  uint32_t press_timestamp;
} btn_t;

static void btn_init(btn_t *btn);
static void btn_process(btn_t *btn);

/// Button pins, index = button index in btn_event_t
static const btn_pin_t btn_pins[] = {
    {.gpio_idx = BTN1_GPIO_IDX, .pin_idx = BTN1_PIN_IDX},
    {.gpio_idx = BTN2_GPIO_IDX, .pin_idx = BTN2_PIN_IDX},
};
_Static_assert(ARRAY_SIZE(btn_pins) == BTN_AMOUNT, "btn_pins must list BTN_AMOUNT buttons");

static btn_t btns[BTN_AMOUNT];
static btn_event_t btn_last_event;

void btns_init(void)
{
  for (uint8_t i = 0; i < BTN_AMOUNT; i++)
  {
    btns[i].pin = &btn_pins[i];
    btns[i].idx = i;
    btn_init(&btns[i]);
  }

  btn_last_event.type = BTN_EVENT_T__NONE;
}

void btns_process(void)
{
  for (uint8_t i = 0; i < BTN_AMOUNT; i++)
  {
    btn_process(&btns[i]);
  }
}

void btns_get_and_clear_last_event(btn_event_t *last_event)
{
  *last_event = btn_last_event;
  btn_last_event.type = BTN_EVENT_T__NONE;
}

static void btn_init(btn_t *btn)
{
  gpio_rcc_cmd(btn->pin->gpio_idx, true);
  gpio_pin_set_in_mode(btn->pin->gpio_idx, btn->pin->pin_idx, GPIO_PIN_PULL__UP);

  btn->input_state_idx = 0;
  btn->is_pressed = false;
  btn->is_long_press = false;
}

static void btn_process(btn_t *btn)
{
  // active low: the button shorts the pulled-up input to ground
  bool is_pressed = !gpio_pin_state(btn->pin->gpio_idx, btn->pin->pin_idx);

  if (!btn->is_pressed)
  {
    if (is_pressed)
    {
      btn->input_state_idx++;
    }
    else
    {
      btn->input_state_idx = 0;
    }

    if (btn->input_state_idx >= BTN_CHANGE_STATE_IDX_THRESHOLD)
    {
      btn->input_state_idx = 0;

      START_TIMER(btn->press_timestamp);
      btn->is_pressed = true;
    }
  }
  else
  {
    if (!btn->is_long_press)
    {
      if (CHECK_TIMER(btn->press_timestamp, BTN_LONGPRESS_DURATION))
      {
        btn->is_long_press = true;

        btn_last_event.btn_idx = btn->idx;
        btn_last_event.type = BTN_EVENT_T__LONGPRESS;
      }
    }

    if (!is_pressed)
    {
      btn->input_state_idx++;
    }
    else
    {
      btn->input_state_idx = 0;
    }

    if (btn->input_state_idx >= BTN_CHANGE_STATE_IDX_THRESHOLD)
    {
      btn->input_state_idx = 0;

      if (!btn->is_long_press)
      {
        btn_last_event.btn_idx = btn->idx;
        btn_last_event.type = BTN_EVENT_T__CLICK;
      }

      btn->is_pressed = false;
      btn->is_long_press = false;
    }
  }
}

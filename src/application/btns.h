#pragma once

/**
 * @file btns.h
 * @brief Buttons: debouncing, click and long press events.
 */

#include <stdint.h>

typedef struct
{
  uint8_t btn_idx;
  enum
  {
    BTN_EVENT_T__NONE,
    BTN_EVENT_T__CLICK,
    BTN_EVENT_T__LONGPRESS,
  } type;
} btn_event_t;

void btns_init(void);
void btns_process(void);
void btns_get_and_clear_last_event(btn_event_t *last_event);

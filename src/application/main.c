/**
 * @file main.c
 * @brief Firmware entry point and main loop.
 */

#include "config.h"

#include <stddef.h>

#include "backleds.h"
#include "backlight.h"
#include "bluetooth.h"
#include "bluetooth_uart.h"
#include "btns.h"
#include "clock_app.h"
#include "iwdg.h"
#include "leds.h"
#include "nvram_settings.h"
#include "rtc.h"
#include "tick_timer.h"
#include "tube.h"

/// Period of the heartbeat flash of LED1, [ms]
#define MAIN_HEARTBEAT_PERIOD 1000

/// On time of the heartbeat flash of LED1, [ms]
#define MAIN_HEARTBEAT_ON_DURATION 10

/// Watchdog timeout, [ms]. The driver assumes the nominal 40 kHz LSI, the F1 datasheet allows
/// 30-60 kHz, so the real timeout is 1.3-2.7 s. The watchdog is fed every 100 ms.
#define MAIN_IWDG_TIMEOUT 2000

int main(void)
{
  nvram_settings_init();
  tick_timer_init(NULL, 0);
  leds_init();
  backleds_init();
  rtc_init();
  bt_uart_init();
  tube_init();
  btns_init();
  backlight_init();
  bt_init();
  clock_app_init();

  uint32_t timestamp_1ms;
  START_TIMER(timestamp_1ms);

  uint32_t timestamp_10ms;
  START_TIMER(timestamp_10ms);

  uint32_t timestamp_100ms;
  START_TIMER(timestamp_100ms);

  uint32_t timestamp_1sec;
  START_TIMER(timestamp_1sec);

  uint32_t timestamp_led = 0;

  // Started after the init: rtc_init() may wait for the LSE crystal for seconds after the backup
  // domain is lost, and a reset in the middle of that wait would only start it over
  iwdg_stop_in_halted_mode();
  iwdg_init(MAIN_IWDG_TIMEOUT);

  while (1)
  {
    if (CHECK_TIMER(timestamp_1ms, 1))
    {
      START_TIMER(timestamp_1ms);

      tube_process();
    }

    if (CHECK_TIMER(timestamp_10ms, 10))
    {
      START_TIMER(timestamp_10ms);

      btns_process();
      nvram_settings_process();
    }

    if (CHECK_TIMER(timestamp_100ms, 100))
    {
      START_TIMER(timestamp_100ms);

      // fed here rather than on every pass: a stopped SysTick also stops this branch
      iwdg_update();

      rtc_process();
      bt_process();
      clock_app_process();
      backlight_process();
    }

    if (CHECK_TIMER(timestamp_1sec, MAIN_HEARTBEAT_PERIOD))
    {
      START_TIMER(timestamp_1sec);

      LED1_ON();
      START_TIMER(timestamp_led);
    }

    if (CHECK_TIMER(timestamp_led, MAIN_HEARTBEAT_ON_DURATION))
    {
      START_TIMER(timestamp_led);

      LED1_OFF();
    }
  }
}

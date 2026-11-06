/**
 * @file leds.c
 * @brief Status LEDs.
 */

#include "config.h"

#include "gpio.h"

#include "leds.h"

void leds_init(void)
{
  gpio_rcc_cmd(LED1_GPIO_IDX, true);
  gpio_rcc_cmd(LED2_GPIO_IDX, true);
  gpio_pin_set_mode(LED1_GPIO_IDX, LED1_PIN_IDX, GPIO_MODE_OUTPUT_PP);
  gpio_pin_set_mode(LED2_GPIO_IDX, LED2_PIN_IDX, GPIO_MODE_OUTPUT_PP);

  LED1_OFF();
  LED2_OFF();
}

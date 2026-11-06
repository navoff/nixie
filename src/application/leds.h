#pragma once

/**
 * @file leds.h
 * @brief Status LEDs.
 */

#include "config.h"

#include "gpio.h"

#define LED1_ON() gpio_pin_cmd(LED1_GPIO_IDX, LED1_PIN_IDX, true)
#define LED1_OFF() gpio_pin_cmd(LED1_GPIO_IDX, LED1_PIN_IDX, false)
#define LED1_TOGGLE() gpio_pin_toggle(LED1_GPIO_IDX, LED1_PIN_IDX)

#define LED2_ON() gpio_pin_cmd(LED2_GPIO_IDX, LED2_PIN_IDX, true)
#define LED2_OFF() gpio_pin_cmd(LED2_GPIO_IDX, LED2_PIN_IDX, false)
#define LED2_TOGGLE() gpio_pin_toggle(LED2_GPIO_IDX, LED2_PIN_IDX)

void leds_init(void);

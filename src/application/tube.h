#pragma once

/**
 * @file tube.h
 * @brief Nixie tubes: multiplexed digit display, blinking, separator dot.
 */

#include <stdbool.h>
#include <stdint.h>

#include "rtc.h"

#define TUBE_AMOUNT 4
#define TUBE_DIGIT_AMOUNT 10

/**
 * @brief Digit positions, also the tube (anode) indexes.
 * The separator dot follows the tubes, so blinking positions run from 0 to TUBE_BLINK_AMOUNT - 1.
 */
typedef enum
{
  TUBE_POS__MINUTE_LO = 0,
  TUBE_POS__MINUTE_HI = 1,
  TUBE_POS__HOUR_LO = 2,
  TUBE_POS__HOUR_HI = 3,
} tube_pos_t;

#define TUBE_BLINK_AMOUNT (TUBE_AMOUNT + 1)
#define TUBE_DOT_IDX TUBE_AMOUNT

typedef enum
{
  TUBE_DOT_MODE__BLINK = 0,
  TUBE_DOT_MODE__ON = 1,
  TUBE_DOT_MODE__OFF = 2,
} tube_dot_mode_t;
#define TUBE_DOT_MODE__AMOUNT 3

#define TUBE_DOT_MODE__DEFAULT TUBE_DOT_MODE__BLINK

void tube_init(void);
void tube_process(void);

void tube_display_clear(void);
void tube_start_display_ind_test(void);
void tube_display_static_time(const rtc_time_t *time);
void tube_display_blink_time(const rtc_time_t *time, uint8_t place_idx);
void tube_dot_set_next_mode(void);
void tube_set_blink_position(uint8_t place_idx);
void tube_display_off(void);
bool tube_display_is_off(void);

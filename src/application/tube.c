/**
 * @file tube.c
 * @brief Nixie tubes: multiplexed digit display, blinking, separator dot.
 */

#include "config.h"

#include "gpio.h"
#include "nvram.h"
#include "tick_timer.h"
#include "utils/assert.h"

#include "tube.h"

/// On time of one digit in the display test mode, [ms]
#define TUBE_IND_TEST_ON_DURATION 500

/// On time of one digit in the blink mode, [ms]
#define TUBE_BLINK_ON_DURATION 450
/// Off time of one digit in the blink mode, [ms]
#define TUBE_BLINK_OFF_DURATION 150

/// On time of the separator dot in the normal mode, [ms]
#define TUBE_DOT_ON_DURATION 200
/// Off time of the separator dot in the normal mode, [ms]
#define TUBE_DOT_OFF_DURATION 800

#define TUBE_DOT_ON() gpio_pin_cmd(TUBE_DOT_GPIO_IDX, TUBE_DOT_PIN_IDX, true)
#define TUBE_DOT_OFF() gpio_pin_cmd(TUBE_DOT_GPIO_IDX, TUBE_DOT_PIN_IDX, false)

typedef struct
{
  uint8_t gpio_idx;
  uint8_t pin_idx;
} tube_gpio_out_t;

static void tube_gpio_init(void);
static void tube_dot_process(void);

static void tube_place_on(uint8_t idx);
static void tube_place_off(uint8_t idx);
static void tube_digit_on(uint8_t idx);
static void tube_digit_off(uint8_t idx);

static void tube_place_all_off(void);
static void tube_digit_all_off(void);

/// Anodes in digit position order (see tube_pos_t)
static const tube_gpio_out_t tube_anodes[TUBE_AMOUNT] = {
    {.gpio_idx = TUBE_ANODE1_GPIO_IDX, .pin_idx = TUBE_ANODE1_PIN_IDX},
    {.gpio_idx = TUBE_ANODE2_GPIO_IDX, .pin_idx = TUBE_ANODE2_PIN_IDX},
    {.gpio_idx = TUBE_ANODE3_GPIO_IDX, .pin_idx = TUBE_ANODE3_PIN_IDX},
    {.gpio_idx = TUBE_ANODE4_GPIO_IDX, .pin_idx = TUBE_ANODE4_PIN_IDX},
};

/// Cathodes, index = digit
static const tube_gpio_out_t tube_cathodes[TUBE_DIGIT_AMOUNT] = {
    {.gpio_idx = TUBE_CATHODE1_GPIO_IDX, .pin_idx = TUBE_CATHODE1_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE2_GPIO_IDX, .pin_idx = TUBE_CATHODE2_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE3_GPIO_IDX, .pin_idx = TUBE_CATHODE3_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE4_GPIO_IDX, .pin_idx = TUBE_CATHODE4_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE5_GPIO_IDX, .pin_idx = TUBE_CATHODE5_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE6_GPIO_IDX, .pin_idx = TUBE_CATHODE6_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE7_GPIO_IDX, .pin_idx = TUBE_CATHODE7_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE8_GPIO_IDX, .pin_idx = TUBE_CATHODE8_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE9_GPIO_IDX, .pin_idx = TUBE_CATHODE9_PIN_IDX},
    {.gpio_idx = TUBE_CATHODE10_GPIO_IDX, .pin_idx = TUBE_CATHODE10_PIN_IDX},
};

static struct
{
  /// Display mode
  enum
  {
    TUBE_ST__OFF,
    /**
     * Display test mode:
     * every digit of every tube is lit in turn.
     * On time of one digit: TUBE_IND_TEST_ON_DURATION.
     */
    TUBE_ST__IND_TEST,
    TUBE_ST__STATIC_DIGITS,
    TUBE_ST__BLINK_DIGITS,
  } state;

  /// Digits shown in the clock mode
  uint8_t display_digit[TUBE_AMOUNT];
  /// Digit currently displayed
  uint8_t current_display_digit;
  /// Index of the tube currently lit
  uint8_t current_display_place_idx;

  struct
  {
    uint32_t timestamp;
    bool is_on;
    /// tube_dot_mode_t, kept as the uint8_t stored in NVRAM
    uint8_t mode;
  } dot;

  struct
  {
    uint32_t timestamp;
    bool is_on;
    /// Index of the tube that is currently blinking
    /// @note Used only in the TUBE_ST__BLINK_DIGITS mode
    uint8_t place_idx;
  } blink;

  struct
  {
    uint32_t timestamp;
    uint8_t place_idx;
    uint8_t digit;
  } ind_test;

} tube_sm;

void tube_init(void)
{
  tube_gpio_init();

  NVRAM_SETTINGS_READ_FIELD(tube_dot_mode, &tube_sm.dot.mode);
  if (tube_sm.dot.mode >= TUBE_DOT_MODE__AMOUNT)
  {
    tube_sm.dot.mode = TUBE_DOT_MODE__DEFAULT;
  }

  tube_sm.dot.is_on = false;
  START_TIMER(tube_sm.dot.timestamp);

  tube_sm.state = TUBE_ST__OFF;
}

void tube_process(void)
{
  tube_dot_process();

  if (tube_sm.state == TUBE_ST__IND_TEST)
  {
    if (CHECK_TIMER(tube_sm.ind_test.timestamp, TUBE_IND_TEST_ON_DURATION))
    {
      START_TIMER(tube_sm.ind_test.timestamp);

      // turn the current digit off
      tube_digit_off(tube_sm.ind_test.digit);

      // advance to the next digit
      tube_sm.ind_test.digit++;

      if (tube_sm.ind_test.digit < TUBE_DIGIT_AMOUNT)
      {
        tube_digit_on(tube_sm.ind_test.digit);
      }
      else // advance to the next tube
      {
        tube_sm.ind_test.digit = 0;

        // turn the current tube off
        tube_place_off(tube_sm.ind_test.place_idx);

        // advance to the next tube
        tube_sm.ind_test.place_idx++;

        if (tube_sm.ind_test.place_idx < TUBE_AMOUNT)
        {
          tube_place_on(tube_sm.ind_test.place_idx);
          tube_digit_on(tube_sm.ind_test.digit);
        }
        else
        {
          // test finished
          tube_sm.state = TUBE_ST__OFF;
        }
      }
    }
  }
  else if ((tube_sm.state == TUBE_ST__STATIC_DIGITS) || (tube_sm.state == TUBE_ST__BLINK_DIGITS))
  {
    // turn the current tube off
    tube_place_off(tube_sm.current_display_place_idx);

    tube_digit_off(tube_sm.current_display_digit);

    // advance to the next tube
    tube_sm.current_display_place_idx++;
    if (tube_sm.current_display_place_idx >= TUBE_AMOUNT)
    {
      tube_sm.current_display_place_idx = 0;
    }

    // select the digit for the tube
    // turn the next tube on
    tube_sm.current_display_digit = tube_sm.display_digit[tube_sm.current_display_place_idx];
    if (tube_sm.state == TUBE_ST__STATIC_DIGITS)
    {
      tube_digit_on(tube_sm.current_display_digit);
      tube_place_on(tube_sm.current_display_place_idx);
    }
    else
    {
      // this is the tube that is currently blinking
      if (tube_sm.current_display_place_idx == tube_sm.blink.place_idx)
      {
        if (tube_sm.blink.is_on)
        {
          if (CHECK_TIMER(tube_sm.blink.timestamp, TUBE_BLINK_ON_DURATION))
          {
            START_TIMER(tube_sm.blink.timestamp);
            tube_sm.blink.is_on = false;
          }
        }
        else
        {
          if (CHECK_TIMER(tube_sm.blink.timestamp, TUBE_BLINK_OFF_DURATION))
          {
            START_TIMER(tube_sm.blink.timestamp);
            tube_sm.blink.is_on = true;
          }
        }

        if (tube_sm.blink.is_on)
        {
          tube_digit_on(tube_sm.current_display_digit);
          tube_place_on(tube_sm.current_display_place_idx);
        }
      }
      else
      {
        tube_digit_on(tube_sm.current_display_digit);
        tube_place_on(tube_sm.current_display_place_idx);
      }
    }
  }
}

/**
 * @brief Blink the separator dot: on for on_duration, then off for off_duration, [ms].
 */
static void tube_dot_blink(uint32_t on_duration, uint32_t off_duration)
{
  if (tube_sm.dot.is_on)
  {
    if (CHECK_TIMER(tube_sm.dot.timestamp, on_duration))
    {
      START_TIMER(tube_sm.dot.timestamp);

      TUBE_DOT_OFF();
      tube_sm.dot.is_on = false;
    }
  }
  else
  {
    if (CHECK_TIMER(tube_sm.dot.timestamp, off_duration))
    {
      START_TIMER(tube_sm.dot.timestamp);

      TUBE_DOT_ON();
      tube_sm.dot.is_on = true;
    }
  }
}

/**
 * @brief Turn the separator dot on if it is off.
 */
static void tube_dot_keep_on(void)
{
  if (!tube_sm.dot.is_on)
  {
    TUBE_DOT_ON();
    tube_sm.dot.is_on = true;
  }
}

static void tube_dot_process(void)
{
  if (tube_sm.state == TUBE_ST__IND_TEST)
  {
    tube_dot_keep_on();
  }
  else if (tube_sm.state == TUBE_ST__STATIC_DIGITS)
  {
    if (tube_sm.dot.mode == TUBE_DOT_MODE__BLINK)
    {
      tube_dot_blink(TUBE_DOT_ON_DURATION, TUBE_DOT_OFF_DURATION);
    }
    else if (tube_sm.dot.mode == TUBE_DOT_MODE__OFF)
    {
      if (tube_sm.dot.is_on)
      {
        TUBE_DOT_OFF();
        tube_sm.dot.is_on = false;
      }
    }
    else if (tube_sm.dot.mode == TUBE_DOT_MODE__ON)
    {
      tube_dot_keep_on();
    }
  }
  else if (tube_sm.state == TUBE_ST__BLINK_DIGITS)
  {
    if (tube_sm.blink.place_idx == TUBE_DOT_IDX)
    {
      tube_dot_blink(TUBE_BLINK_ON_DURATION, TUBE_BLINK_OFF_DURATION);
    }
    else
    {
      tube_dot_keep_on();
    }
  }
}

/**
 * Start the display test mode (see TUBE_ST__IND_TEST).
 */
void tube_start_display_ind_test(void)
{
  tube_display_clear();

  tube_sm.ind_test.digit = 0;
  tube_sm.ind_test.place_idx = 0;

  tube_place_on(tube_sm.ind_test.place_idx);
  tube_digit_on(tube_sm.ind_test.digit);

  START_TIMER(tube_sm.ind_test.timestamp);
  tube_sm.state = TUBE_ST__IND_TEST;
}

static void tube_from_time_to_digits(uint8_t *digits, const rtc_time_t *time)
{
  digits[TUBE_POS__MINUTE_LO] = time->minute_lo;
  digits[TUBE_POS__MINUTE_HI] = time->minute_hi;
  digits[TUBE_POS__HOUR_LO] = time->hour_lo;
  digits[TUBE_POS__HOUR_HI] = time->hour_hi;
}

void tube_dot_set_next_mode(void)
{
  tube_sm.dot.mode++;
  if (tube_sm.dot.mode >= TUBE_DOT_MODE__AMOUNT)
  {
    tube_sm.dot.mode = 0;
  }

  NVRAM_SETTINGS_WRITE_FIELD(tube_dot_mode, &tube_sm.dot.mode);
}

void tube_display_static_time(const rtc_time_t *time)
{
  tube_from_time_to_digits(tube_sm.display_digit, time);
  tube_sm.state = TUBE_ST__STATIC_DIGITS;
}

void tube_display_blink_time(const rtc_time_t *time, uint8_t place_idx)
{
  if (place_idx >= TUBE_AMOUNT)
    return;

  tube_from_time_to_digits(tube_sm.display_digit, time);

  tube_sm.blink.place_idx = place_idx;

  if (tube_sm.state != TUBE_ST__BLINK_DIGITS)
  {
    tube_display_clear();
    tube_sm.blink.is_on = false;
    START_TIMER(tube_sm.blink.timestamp);
  }

  tube_sm.state = TUBE_ST__BLINK_DIGITS;
}

void tube_set_blink_position(uint8_t place_idx)
{
  if (place_idx >= TUBE_BLINK_AMOUNT)
    return;
  if (tube_sm.state != TUBE_ST__BLINK_DIGITS)
    return;

  tube_sm.blink.place_idx = place_idx;
}

void tube_display_off(void)
{
  tube_display_clear();
  tube_sm.state = TUBE_ST__OFF;
}

bool tube_display_is_off(void)
{
  return (tube_sm.state == TUBE_ST__OFF);
}

static void tube_gpio_init(void)
{
  gpio_rcc_cmd(0, true);
  gpio_rcc_cmd(1, true);

  for (uint8_t i = 0; i < TUBE_AMOUNT; i++)
  {
    gpio_pin_set_mode(tube_anodes[i].gpio_idx, tube_anodes[i].pin_idx, GPIO_MODE_OUTPUT_PP);
    gpio_pin_cmd(tube_anodes[i].gpio_idx, tube_anodes[i].pin_idx, false);
  }

  for (uint8_t i = 0; i < TUBE_DIGIT_AMOUNT; i++)
  {
    gpio_pin_set_mode(tube_cathodes[i].gpio_idx, tube_cathodes[i].pin_idx, GPIO_MODE_OUTPUT_PP);
    gpio_pin_cmd(tube_cathodes[i].gpio_idx, tube_cathodes[i].pin_idx, false);
  }

  gpio_pin_set_mode(TUBE_DOT_GPIO_IDX, TUBE_DOT_PIN_IDX, GPIO_MODE_OUTPUT_PP);
  TUBE_DOT_OFF();
}

/**
 * @brief Turn one tube (digit position) on.
 * @note The other tubes keep their state.
 * @param idx - tube index, 0 to (TUBE_AMOUNT - 1)
 */
static void tube_place_on(uint8_t idx)
{
  hal_assert(idx < TUBE_AMOUNT);

  gpio_pin_cmd(tube_anodes[idx].gpio_idx, tube_anodes[idx].pin_idx, true);
}

/**
 * @brief Turn one tube (digit position) off.
 * @note The other tubes keep their state.
 * @param idx - tube index, 0 to (TUBE_AMOUNT - 1)
 */
static void tube_place_off(uint8_t idx)
{
  hal_assert(idx < TUBE_AMOUNT);

  gpio_pin_cmd(tube_anodes[idx].gpio_idx, tube_anodes[idx].pin_idx, false);
}

/**
 * @brief Turn one digit (cathode) on.
 * @note The other digits keep their state.
 * @param idx - digit index, 0 to (TUBE_DIGIT_AMOUNT - 1)
 */
static void tube_digit_on(uint8_t idx)
{
  hal_assert(idx < TUBE_DIGIT_AMOUNT);

  gpio_pin_cmd(tube_cathodes[idx].gpio_idx, tube_cathodes[idx].pin_idx, true);
}

/**
 * @brief Turn one digit (cathode) off.
 * @note The other digits keep their state.
 * @param idx - digit index, 0 to (TUBE_DIGIT_AMOUNT - 1)
 */
static void tube_digit_off(uint8_t idx)
{
  hal_assert(idx < TUBE_DIGIT_AMOUNT);

  gpio_pin_cmd(tube_cathodes[idx].gpio_idx, tube_cathodes[idx].pin_idx, false);
}

/**
 * @brief Turn all tubes off.
 */
static void tube_place_all_off(void)
{
  for (uint8_t i = 0; i < TUBE_AMOUNT; i++)
  {
    tube_place_off(i);
  }
}

/**
 * @brief Turn all digits (cathodes) off.
 */
static void tube_digit_all_off(void)
{
  for (uint8_t i = 0; i < TUBE_DIGIT_AMOUNT; i++)
  {
    tube_digit_off(i);
  }
}

void tube_display_clear(void)
{
  tube_place_all_off();
  tube_digit_all_off();
  TUBE_DOT_OFF();
  tube_sm.dot.is_on = false;
}

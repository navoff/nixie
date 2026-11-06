/**
 * @file bluetooth.c
 * @brief HC-06 Bluetooth module: reset after power-up and a periodic AT check over UART.
 */

#include "config.h"

#include <stdbool.h>

#include "bluetooth_uart.h"
#include "gpio.h"
#include "tick_timer.h"

#include "bluetooth.h"

// The firmware holds the line low for BT_START_DELAY after power-up, then keeps it high: low is
// taken to be the reset state of the module (inferred from this sequence, not checked against
// the schematic)
#define BT_RESET_PIN_HIGH() gpio_pin_cmd(BT_RESET_GPIO_IDX, BT_RESET_PIN_IDX, true)
#define BT_RESET_PIN_LOW() gpio_pin_cmd(BT_RESET_GPIO_IDX, BT_RESET_PIN_IDX, false)

/// Delay from bt_init() to the release of the reset line, [ms]
#define BT_START_DELAY 1000
/// Time given to the module to start after the reset line is released, [ms]
#define BT_RESET_DELAY 500
/// Period of the "AT" check, [ms]
#define BT_PING_PERIOD 2000
/// Time to wait for the answer to "AT", [ms]
#define BT_PING_TIMEOUT 1000

#define BT_RX_PROCESS_BUF_SIZE 128

#define BT_EVENT__RX_OK 0x00000001
#define BT_EVENT__RX_SET_NAME 0x00000002
#define BT_EVENT__RX_SET_PIN 0x00000004
#define BT_EVENT__TIMEOUT 0x80000000

typedef struct
{
  const char *str;
  const uint32_t msk;
} bt_rx_event_t;

typedef struct
{
  const char *str;
  const uint32_t timeout;
  const uint32_t rx_ok_msk;
} bt_script_t;

typedef struct
{
  enum
  {
    BT_ST__WAIT_BEFORE_START,
    BT_ST__START,
    BT_ST__RESET_DELAY,
    BT_ST__PRE_RUNNING,
    BT_ST__RUNNING,
    BT_ST__WAIT_SCRIPT_OK,
  } state;

  uint8_t rx_process_buf[BT_RX_PROCESS_BUF_SIZE];
  uint16_t rx_process_buf_idx;
  uint32_t timestamp;
  uint32_t ping_timestamp;
  uint32_t script_timestamp;
  uint32_t events;

  const bt_script_t *current_script;
} bt_t;

static void bt_rx_process(void);
static void bt_tx_script(const bt_script_t *script);

static bool bt_buf_ends_with_str(const char *str, const uint8_t *buf, uint16_t buf_size);

static bt_t bt;

/// Module answers, matched against the received bytes upper-cased
static const bt_rx_event_t bt_rx_events[] = {
    {.str = "OK", .msk = BT_EVENT__RX_OK},
    {.str = "SETNAME", .msk = BT_EVENT__RX_SET_NAME},
    {.str = "SETPIN", .msk = BT_EVENT__RX_SET_PIN},
    {.str = ""},
};

static const bt_script_t bt_script__ping = {
    .str = "AT",
    .timeout = BT_PING_TIMEOUT,
    .rx_ok_msk = BT_EVENT__RX_OK,
};

static uint8_t bt_to_upper(uint8_t c)
{
  return ((c >= 'a') && (c <= 'z')) ? c - ('a' - 'A') : c;
}

void bt_init(void)
{
  gpio_rcc_cmd(BT_RESET_GPIO_IDX, true);
  gpio_pin_set_mode(BT_RESET_GPIO_IDX, BT_RESET_PIN_IDX, GPIO_MODE_OUTPUT_PP);

  BT_RESET_PIN_LOW();

  START_TIMER(bt.timestamp);
  bt.state = BT_ST__WAIT_BEFORE_START;
}

void bt_process(void)
{
  switch (bt.state)
  {
    case BT_ST__WAIT_BEFORE_START:
      if (CHECK_TIMER(bt.timestamp, BT_START_DELAY))
      {
        bt.state = BT_ST__START;
      }
      break;

    case BT_ST__START:
      BT_RESET_PIN_HIGH();
      START_TIMER(bt.timestamp);
      bt.state = BT_ST__RESET_DELAY;
      break;

    case BT_ST__RESET_DELAY:
      if (CHECK_TIMER(bt.timestamp, BT_RESET_DELAY))
      {
        bt.state = BT_ST__PRE_RUNNING;
      }
      break;

    case BT_ST__PRE_RUNNING:
      bt.events = 0;
      bt.rx_process_buf_idx = 0;
      START_TIMER(bt.ping_timestamp);
      bt.state = BT_ST__RUNNING;
      break;

    case BT_ST__RUNNING:
      if (CHECK_TIMER(bt.ping_timestamp, BT_PING_PERIOD))
      {
        START_TIMER(bt.ping_timestamp);

        bt_tx_script(&bt_script__ping);
        bt.state = BT_ST__WAIT_SCRIPT_OK;
      }
      break;

    case BT_ST__WAIT_SCRIPT_OK:
      if (CHECK_TIMER(bt.script_timestamp, bt.current_script->timeout))
      {
        bt.state = BT_ST__RUNNING;
        bt.events |= BT_EVENT__TIMEOUT;
        break;
      }

      if ((bt.events & bt.current_script->rx_ok_msk) == bt.current_script->rx_ok_msk)
      {
        bt.state = BT_ST__RUNNING;
        break;
      }
      break;
  }

  bt_rx_process();
}

static void bt_tx_script(const bt_script_t *script)
{
  bt.current_script = script;
  bt.events &= ~(bt.current_script->rx_ok_msk | BT_EVENT__TIMEOUT);

  bt_uart_tx_fifo_put_str(bt.current_script->str);

  START_TIMER(bt.script_timestamp);
}

static void bt_rx_process(void)
{
  uint8_t data;
  while (bt_uart_rx_fifo_get(&data) == ERR_OK)
  {
    // no room left in the buffer
    if (bt.rx_process_buf_idx >= BT_RX_PROCESS_BUF_SIZE)
    {
      bt.rx_process_buf_idx = 0;
    }

    bt.rx_process_buf[bt.rx_process_buf_idx++] = bt_to_upper(data);

    for (uint8_t i = 0; bt_rx_events[i].str[0] != 0; i++)
    {
      if (bt_buf_ends_with_str(bt_rx_events[i].str, bt.rx_process_buf, bt.rx_process_buf_idx))
      {
        bt.events |= bt_rx_events[i].msk;
        bt.rx_process_buf_idx = 0;
        break;
      }
    }
  }
}

/**
 * @brief Check whether the received bytes end with a string.
 * @note Comparing the tail, not the whole buffer, lets an answer be found after stray bytes
 * (line noise, line endings, answers not in bt_rx_events).
 * @param str - string to look for (must be null-terminated and not empty)
 * @param buf - received bytes
 * @param buf_size - number of bytes in buf
 * @return true if the last bytes of the buffer equal the string
 */
static bool bt_buf_ends_with_str(const char *str, const uint8_t *buf, uint16_t buf_size)
{
  uint16_t len = 0;
  while (str[len] != 0)
  {
    len++;
  }

  if (len > buf_size)
  {
    return false;
  }

  const uint8_t *tail = &buf[buf_size - len];
  for (uint16_t i = 0; i < len; i++)
  {
    if (tail[i] != (uint8_t)str[i])
    {
      return false;
    }
  }

  return true;
}

#pragma once

/**
 * @file bluetooth_uart.h
 * @brief UART link to the Bluetooth module on top of the HAL uart driver.
 */

#include <stdint.h>

#include "utils/errors.h"

void bt_uart_init(void);
error_t bt_uart_rx_fifo_get(uint8_t *data);
error_t bt_uart_tx_fifo_put(uint8_t data);
error_t bt_uart_tx_fifo_put_str(const char *str);

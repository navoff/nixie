#pragma once

/**
 * @file bluetooth.h
 * @brief HC-06 Bluetooth module: reset after power-up and a periodic AT check over UART.
 */

void bt_init(void);
void bt_process(void);

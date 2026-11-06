/**
 * @file bluetooth_uart.c
 * @brief UART link to the Bluetooth module on top of the HAL uart driver.
 */

#include "config.h"

#include "uart.h"

#include "bluetooth_uart.h"

#define BT_UART_BAUDRATE 9600

#define BT_UART_RX_BUF_SIZE 256
#define BT_UART_TX_BUF_SIZE 256

static uint8_t bt_uart_rx_buf[BT_UART_RX_BUF_SIZE];

static uint8_t bt_uart_tx_buf[BT_UART_TX_BUF_SIZE];

void bt_uart_init(void)
{
  // USART1 sits on PB6/PB7: hal remaps it when it sets up the pins
  uart_init_struct_t uart_init_struct;
  // Defaults for the fields set below and, above all, RS-485 off: without this call the rs485
  // fields were left with whatever was on the stack
  uart_struct_init(&uart_init_struct);
  uart_init_struct.baudrate = BT_UART_BAUDRATE;
  uart_init_struct.uart_number = BT_UART_NUMBER;

  uart_init_struct.tx.mode = UART_LINE_MODE__IRQ;
  uart_init_struct.tx.gpio_idx = BT_UART_TX_GPIO_IDX;
  uart_init_struct.tx.pin_idx = BT_UART_TX_PIN_IDX;
  uart_init_struct.tx.buf = bt_uart_tx_buf;
  uart_init_struct.tx.buf_size = BT_UART_TX_BUF_SIZE;

  uart_init_struct.rx.mode = UART_LINE_MODE__DMA;
  uart_init_struct.rx.gpio_idx = BT_UART_RX_GPIO_IDX;
  uart_init_struct.rx.pin_idx = BT_UART_RX_PIN_IDX;
  uart_init_struct.rx.dma_number = BT_UART_RX_DMA_NUMBER;
  uart_init_struct.rx.dma_channel_idx = BT_UART_RX_DMA_CHANNEL_NUMBER - 1;
  uart_init_struct.rx.buf = bt_uart_rx_buf;
  uart_init_struct.rx.buf_size = BT_UART_RX_BUF_SIZE;

  uart_x_init(BT_UART_NUMBER, &uart_init_struct);
}

error_t bt_uart_rx_fifo_get(uint8_t *data)
{
  return uart_x_rx_byte(BT_UART_NUMBER, data);
}

error_t bt_uart_tx_fifo_put(uint8_t data)
{
  return uart_x_tx_byte(BT_UART_NUMBER, data);
}

error_t bt_uart_tx_fifo_put_str(const char *str)
{
  // uart_x_tx_str() only reads the string
  return uart_x_tx_str(BT_UART_NUMBER, (char *)str);
}

#ifndef __UART_PORT_H
#define __UART_PORT_H

#include <stdint.h>

/* 底层串口发送原型，由 uart_port.c 通过 /dev/ttyUSB1 实现 */
void uart_send_data(uint8_t *pbuf, uint16_t len);

/* 打开 /dev/ttyUSB1，波特率 115200。失败返回 -1 */
int uart_port_open(const char *dev, uint32_t baudrate);
void uart_port_close(void);

#endif

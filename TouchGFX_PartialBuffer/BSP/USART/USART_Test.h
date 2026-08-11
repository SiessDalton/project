#include "usart.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "cmsis_os2.h"

extern osMutexId_t uartTxMutexHandle;

#ifndef __USART_TEST_H
#define __USART_TEST_H

void uart_send(const char *format, ...);
void uart_send_raw(uint8_t *data, uint16_t len);

#endif

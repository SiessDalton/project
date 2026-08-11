#ifndef __MYI2C_H
#define __MYI2C_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"  // 添加 FreeRTOS 头文件

void MyI2C_Start(void);
void MyI2C_Stop(void);
void MyI2C_SendByte(uint8_t Byte);
uint8_t MyI2C_ReceiveByte(void);
void MyI2C_SendAck(uint8_t AckBit);
uint8_t MyI2C_ReceiveAck(void);

#endif

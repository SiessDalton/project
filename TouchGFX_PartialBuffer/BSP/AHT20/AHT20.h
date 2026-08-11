#ifndef __AHT20_H
#define __AHT20_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "cmsis_os2.h"
#include "i2c.h"
#include "./BSP/USART/USART_Test.h"

// I2C地址（7位地址，HAL库会自动处理读写位）
#define AHT20_ADDRESS    0x38   // 7位I2C地址

// 控制指令
#define AHT20_INIT       0xBE   // 初始化
#define AHT20_MEASURE    0xAC   // 触发测量
#define AHT20_PARAM1     0x33   // 参数1
#define AHT20_PARAM2     0x00   // 参数2
#define AHT20_RESET      0xBA   // 软复位

// 函数声明
uint8_t AHT20_Init(I2C_HandleTypeDef *hi2c);
uint8_t AHT20_ReadData(I2C_HandleTypeDef *hi2c, float *temp, float *humi);
void AHT20_Reset(I2C_HandleTypeDef *hi2c);

//FreeRTOS Task
void StartAHT20Task(void *argument);

/* 最新温湿度数据 */
extern volatile float aht20_temperature;
extern volatile float aht20_humidity;

#endif

#ifndef __BH1750_H
#define __BH1750_H

#include "main.h"
#include "./BSP/MyI2C/MyI2C.h"
#include "./BSP/USART/USART_Test.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

// BH1750 器件地址 (ADDR引脚接GND时 0x46，接VCC时0x47)
#define BH1750_ADDR_WRITE 0x46  // 写地址
#define BH1750_ADDR_READ  0x47  // 读地址

// BH1750 命令字
#define BH1750_POWER_DOWN     0x00  // 掉电
#define BH1750_POWER_ON       0x01  // 上电
#define BH1750_RESET          0x07  // 复位

/*MODE1：原始值 ÷ 1.2 = 真实照度 (lx)
  MODE2：原始值 ÷ 2.4 = 真实照度 (lx)*/
#define BH1750_CONT_H_MODE1   0x10  // 连续高分辨率模式1  1lx  120ms
#define BH1750_CONT_H_MODE2   0x11  // 连续高分辨率模式2  0.5lx
#define BH1750_CONT_L_MODE    0x13  // 连续低分辨率模式  4lx
#define BH1750_ONCE_H_MODE1   0x20  // 一次高分辨率模式1  自动掉电
#define BH1750_ONCE_H_MODE2   0x21  // 一次高分辨率模式2
#define BH1750_ONCE_L_MODE    0x23  // 一次低分辨率模式

//函数声明
void BH1750_Init(void);
double BH1750_ReadLux(void);

/* LCD 背光亮度控制 (软件 PWM) */
void LCD_Backlight_Init(void);
void LCD_SetBrightness(uint8_t percent);   /* 0~100 */
uint8_t LCD_GetBrightness(void);

//FreeRTOS 任务
void StartBH1750Task(void *argument);       /* 光照读取 + 自动调光 */
void StartBacklightPWMTask(void *argument); /* 软件 PWM 输出 */

/* 自动亮度开关 (0=关闭, 1=开启) */
extern volatile uint8_t bh1750_auto_enabled;

#endif

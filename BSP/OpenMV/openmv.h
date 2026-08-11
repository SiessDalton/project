// openmv.h - OpenMV 摄像头通信模块
#ifndef __OPENMV_H
#define __OPENMV_H

#include "main.h"
#include "usart.h"
#include <stdint.h>
#include "FreeRTOS.h"
#include "cmsis_os2.h"

// 二进制帧协议常量
#define OPENMV_FRAME_HEAD1    0xAA
#define OPENMV_FRAME_HEAD2    0xBB
#define OPENMV_FRAME_TAIL     0x55

// 命令码 (STM32 → OpenMV)
#define OPENMV_CMD_START        0x01
#define OPENMV_CMD_STOP         0x00
#define OPENMV_CMD_FATIGUE      0x02
#define OPENMV_CMD_TRACK        0x03
#define OPENMV_CMD_POSTURE      0x04

// 结果类型 (OpenMV → STM32)
#define OPENMV_RES_FATIGUE      0x10   // 疲劳状态
#define OPENMV_RES_POSTURE      0x11   // 坐姿状态

// 疲劳值 (三状态)
#define OPENMV_FATIGUE_AWAKE    0x00   // 清醒
#define OPENMV_FATIGUE_FATIGUE  0x01   // 疲劳 (快速跳变)
#define OPENMV_FATIGUE_SLEEP    0x02   // 睡眠

// 坐姿值
#define OPENMV_POSTURE_GOOD     0x00   // 正常
#define OPENMV_POSTURE_HUNCH    0x01   // 驼背

// 接收环形缓冲区
#define OPENMV_RX_BUF_SIZE  256

typedef struct {
    uint8_t  data[OPENMV_RX_BUF_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} OpenMV_RxBuffer_t;

// OpenMV 结果结构体
typedef struct {
    uint8_t  fatigue_state;    // 0=awake, 1=closed, 2=yawn
    uint8_t  posture_state;    // 0=good, 1=hunch, 2=near, 3=far
    uint8_t  updated;          // 有新数据标志
} OpenMV_Result_t;

// API
void OpenMV_Init(UART_HandleTypeDef *huart);
void OpenMV_SendCmd(uint8_t cmd);
void OpenMV_Start(void);
void OpenMV_Stop(void);
void OpenMV_FatigueOn(void);
void OpenMV_TrackMode(void);
void OpenMV_PostureOn(void);

// UART 接收回调（供统一 HAL_UART_RxCpltCallback 调用）
void OpenMV_RxCpltCallback(UART_HandleTypeDef *huart);

// 获取接收缓冲区
OpenMV_RxBuffer_t* OpenMV_GetRxBuffer(void);

// 结果获取
OpenMV_Result_t* OpenMV_GetResult(void);
void OpenMV_ParseResult(void);

#endif

// ld2410.h
#ifndef __LD2410_H
#define __LD2410_H

#include "main.h"
#include "../USART/USART_Test.h"
#include <stdint.h>
#include <string.h>
#include "FreeRTOS.h"
#include "cmsis_os2.h"

// LD2410 数据帧标记
#define LD2410_FRAME_HEADER1     0xF4
#define LD2410_FRAME_HEADER2     0xF3
#define LD2410_FRAME_HEADER3     0xF2
#define LD2410_FRAME_HEADER4     0xF1
#define LD2410_FRAME_TAIL1       0xF8
#define LD2410_FRAME_TAIL2       0xF7
#define LD2410_FRAME_TAIL3       0xF6
#define LD2410_FRAME_TAIL4       0xF5

// 配置模式命令前缀
#define LD2410_CMD_PREFIX1       0xFD
#define LD2410_CMD_PREFIX2       0xFC
#define LD2410_CMD_PREFIX3       0xFB
#define LD2410_CMD_PREFIX4       0xFA

// 命令码
#define LD2410_CMD_ENABLE_CONFIG 0xFF
#define LD2410_CMD_EXIT_CONFIG   0xFE
#define LD2410_CMD_READ_PARAM    0x61
#define LD2410_CMD_SET_PARAM     0x60

// 环形缓冲区大小
#define LD2410_RX_BUF_SIZE       256
#define LD2410_MAX_FRAME_SIZE    64

// 雷达状态
typedef enum
{
    LD2410_STATE_IDLE = 0,
    LD2410_STATE_CONFIG,
    LD2410_STATE_NORMAL
} LD2410_State_t;

// 运动目标信息
typedef struct
{
    uint8_t  target_exist;      // 0:无目标, 1:有目标
    uint16_t distance;          // 距离 cm
    uint16_t energy;            // 能量值
} LD2410_Target_t;

// 雷达数据
typedef struct
{
    LD2410_Target_t moving_target;      // 运动目标
    LD2410_Target_t stationary_target;  // 静止目标
    uint8_t         motion_state;       // 0:无人, 1:有人运动
    uint8_t         data_ready;         // 有新数据待读取
    uint16_t        frame_count;        // 累计有效帧数
    uint16_t        byte_count;         // 累计接收字节数
    uint16_t        line_hit;           // 调试: 行解析次数
    uint16_t        dist_hit;           // 调试: distance 匹配次数
} LD2410_Data_t;

// API
void     LD2410_Init(UART_HandleTypeDef *huart);
void     LD2410_StartReceive(void);
void     LD2410_SendCommand(uint8_t *cmd, uint8_t len);
void     LD2410_EnterConfigMode(void);
void     LD2410_ExitConfigMode(void);
void     LD2410_ReadParams(void);
void     LD2410_ProcessData(void);
LD2410_Data_t* LD2410_GetData(void);

// UART 接收回调（供统一 HAL_UART_RxCpltCallback 调用）
void     LD2410_RxCpltCallback(UART_HandleTypeDef *huart);

// 工具函数
uint8_t* LD2410_U16ToStr(uint16_t num, uint8_t *buf);
uint8_t* LD2410_U8ToHex(uint8_t val, uint8_t *buf);

// 获取原始字节快照 (用于调试)
uint8_t  LD2410_GetRawBytes(uint8_t *dst, uint8_t maxlen);

//FreeRTOS Task
void LD2410_ProcessTask(void *argument);

#endif

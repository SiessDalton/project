#ifndef __ASRPRO_H
#define __ASRPRO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32h7xx_hal.h"
#include "usart.h"

/* ========================================================================== */
/*                           天问ASRPRO V2.0 通信协议                           */
/* ========================================================================== */

/*
 * 通信接口: USART3 (9600-8-N-1)
 * 接线:
 *   STM32 PD8 (USART3_TX) -> ASRPRO RXD
 *   STM32 PD9 (USART3_RX) -> ASRPRO TXD
 *   GND 共地
 *
 * 协议格式 (文本模式):
 *   发送: "CMD:<指令>\r\n"
 *   接收: "ACK:<结果>\r\n" 或 "EVT:<事件>\r\n"
 *
 * 协议格式 (HEX模式):
 *   发送: [帧头0xAA] [指令] [数据...] [校验] [帧尾0x55]
 *   接收: [帧头0xAA] [状态] [数据...] [校验] [帧尾0x55]
 */

/* ----------------------------- 协议常量定义 -------------------------------- */

/* 帧头帧尾 (HEX模式) */
#define ASRPRO_FRAME_HEAD         0xAA
#define ASRPRO_FRAME_TAIL         0x55

/* 指令定义 */
#define ASRPRO_CMD_QUERY_STATUS   0x01    /* 查询ASRPRO状态 */
#define ASRPRO_CMD_WAKE_UP        0x02    /* 唤醒ASRPRO */
#define ASRPRO_CMD_SLEEP          0x03    /* 休眠ASRPRO */
#define ASRPRO_CMD_SET_VOLUME     0x04    /* 设置音量 (0-100) */
#define ASRPRO_CMD_PLAY_TTS       0x05    /* 播放TTS语音 */
#define ASRPRO_CMD_PLAY_INDEX     0x06    /* 按索引播放音频 */
#define ASRPRO_CMD_GET_RESULT     0x07    /* 获取识别结果 */
#define ASRPRO_CMD_NET_CHECK      0x08    /* 网络检测 */
#define ASRPRO_CMD_NET_STATUS     0x09    /* 查询网络状态 */

/* 响应状态 */
#define ASRPRO_STATUS_OK          0x00    /* 成功 */
#define ASRPRO_STATUS_ERROR       0x01    /* 错误 */
#define ASRPRO_STATUS_BUSY        0x02    /* 忙碌 */
#define ASRPRO_STATUS_TIMEOUT     0x03    /* 超时 */

/* 识别事件 */
#define ASRPRO_EVT_WAKE           0x10    /* 唤醒事件 */
#define ASRPRO_EVT_RECOGNIZE      0x11    /* 识别到语音 */
#define ASRPRO_EVT_NOISE          0x12    /* 噪声 */
#define ASRPRO_EVT_TIMEOUT        0x13    /* 识别超时 */

/* 网络状态 */
#define ASRPRO_NET_DISCONNECTED   0x00    /* 网络断开 */
#define ASRPRO_NET_CONNECTING     0x01    /* 正在连接 */
#define ASRPRO_NET_CONNECTED      0x02    /* 已连接 */

/* 超时定义 */
#define ASRPRO_TIMEOUT_DEFAULT    1000    /* 默认超时 1s */
#define ASRPRO_TIMEOUT_TTS        5000    /* TTS超时 5s */
#define ASRPRO_TIMEOUT_NET        3000    /* 网络操作超时 3s */

/* 缓冲区大小 */
#define ASRPRO_CMD_BUF_SIZE       128
#define ASRPRO_EVT_BUF_SIZE       64
#define ASRPRO_RX_BUF_SIZE        256

/* 接收状态 */
#define ASRPRO_RX_IDLE            0
#define ASRPRO_RX_COMPLETE        1

/* ----------------------------- 数据结构定义 -------------------------------- */

/**
 * @brief ASRPRO 工作状态
 */
typedef enum
{
  ASRPRO_STATE_IDLE = 0,        /* 空闲 */
  ASRPRO_STATE_LISTENING,       /* 正在监听 */
  ASRPRO_STATE_RECOGNIZING,     /* 正在识别 */
  ASRPRO_STATE_PLAYING,         /* 正在播放 */
  ASRPRO_STATE_NET_CHECKING,    /* 网络检测中 */
  ASRPRO_STATE_ERROR            /* 错误状态 */
} ASRPRO_State_t;

/**
 * @brief ASRPRO 句柄
 */
typedef struct
{
  ASRPRO_State_t  state;                        /* 当前状态 */
  uint8_t         net_status;                   /* 网络状态 */
  uint8_t         last_cmd;                     /* 最近一次指令 */
  uint8_t         last_result[ASRPRO_EVT_BUF_SIZE]; /* 最近一次识别结果 */
  uint8_t         result_len;                   /* 结果长度 */
  uint32_t        last_active_tick;             /* 最近活动时间 */
} ASRPRO_Handle_t;

/* ----------------------------- 函数声明 ----------------------------------- */

/**
 * @brief 初始化ASRPRO
 * @retval 0=成功, 其他=失败
 */
uint8_t ASRPRO_Init(void);

/**
 * @brief 发送指令到ASRPRO (HEX模式)
 * @param  cmd:  指令码
 * @param  data: 附加数据 (可为NULL)
 * @param  len:  数据长度
 * @retval 0=成功, 其他=失败
 */
uint8_t ASRPRO_SendCmd(uint8_t cmd, uint8_t *data, uint8_t len);

/**
 * @brief 发送文本指令到ASRPRO (文本模式)
 * @param  cmd_str: 指令字符串
 * @retval 0=成功, 其他=失败
 */
uint8_t ASRPRO_SendTextCmd(const char *cmd_str);

/**
 * @brief 查询ASRPRO状态
 * @retval ASRPRO_State_t 当前状态
 */
ASRPRO_State_t ASRPRO_GetState(void);

/**
 * @brief 获取识别结果
 * @param  buf: 结果缓冲区
 * @param  len: 结果长度指针
 * @retval 0=有结果, 1=无结果
 */
uint8_t ASRPRO_GetResult(uint8_t *buf, uint8_t *len);

/**
 * @brief 设置音量
 * @param  volume: 音量值 (0-100)
 * @retval 0=成功
 */
uint8_t ASRPRO_SetVolume(uint8_t volume);

/**
 * @brief 播放TTS语音
 * @param  text: 要播报的文本
 * @retval 0=成功
 */
uint8_t ASRPRO_PlayTTS(const char *text);

/**
 * @brief 按索引播放音频
 * @param  index: 音频索引号
 * @retval 0=成功
 */
uint8_t ASRPRO_PlayIndex(uint16_t index);

/**
 * @brief 网络连通性检测
 * @retval ASRPRO_NET_xxx 网络状态
 */
uint8_t ASRPRO_NetCheck(void);

/**
 * @brief 查询网络状态
 * @retval ASRPRO_NET_xxx 网络状态
 */
uint8_t ASRPRO_GetNetStatus(void);

/* ======================== 屏幕语音导航 ======================== */

/**
 * @brief 屏幕导航命令类型 (由语音识别产生)
 */
typedef enum
{
  ASRPRO_SCREEN_CMD_NONE = 0,   /* 无命令 */
  ASRPRO_SCREEN_CMD_HOME,       /* 返回主页面 */
  ASRPRO_SCREEN_CMD_STUDY,      /* 进入专注模式 */
  ASRPRO_SCREEN_CMD_SLEEP,      /* 进入助眠模式 */
  ASRPRO_SCREEN_CMD_TIMER,      /* 开启定时功能 */
  ASRPRO_SCREEN_CMD_MORE,       /* 进入更多 (Screen1) */
  ASRPRO_SCREEN_CMD_TEMP,       /* 查看实时温度 (Screen2) */
  ASRPRO_SCREEN_CMD_BRON,       /* 开启自动亮度 */
  ASRPRO_SCREEN_CMD_BROF,       /* 关闭自动亮度 */
  ASRPRO_SCREEN_CMD_HLTH,       /* 进入健康检测 (Screen3) */
  ASRPRO_SCREEN_CMD_PTON,       /* 开启坐姿识别 */
  ASRPRO_SCREEN_CMD_PTOF,       /* 关闭坐姿识别 */
  ASRPRO_SCREEN_CMD_FTON,       /* 开启疲劳检测 */
  ASRPRO_SCREEN_CMD_FTOF        /* 关闭疲劳检测 */
} ASRPRO_ScreenCmd_t;

/**
 * @brief  检查是否有屏幕导航语音命令
 * @note   从USART3接收缓冲区解析来自ASRPRO的文本命令:
 *         "HOME\n"   → 返回主页面 (HomeScreen)
 *         "STUDY\n"  → 进入专注模式 (HomeScreen_1)
 *         "SLEEP\n"  → 进入助眠模式 (HomeScreen_2)
 *         "TIMER\n"  → 开启定时功能 (HomeScreen_1 + 自动开始倒计时)
 * @retval ASRPRO_ScreenCmd_t 命令类型, ASRPRO_SCREEN_CMD_NONE=无命令
 */
ASRPRO_ScreenCmd_t ASRPRO_CheckScreenCommand(void);

/**
 * @brief  屏幕命令回调函数类型
 * @param  cmd: 识别到的屏幕导航命令
 */
typedef void (*ASRPRO_ScreenCmdCallback_t)(ASRPRO_ScreenCmd_t cmd);

/**
 * @brief  注册屏幕命令回调函数
 * @note   当ASRPRO_Process()检测到屏幕导航命令时, 通过回调通知调用方
 * @param  cb: 回调函数指针
 */
void ASRPRO_RegisterScreenCmdCallback(ASRPRO_ScreenCmdCallback_t cb);

/**
 * @brief  ASRPRO数据处理函数 (在FreeRTOS任务中周期调用)
 * @note   优先检查屏幕导航命令, 非屏幕命令则走正常解析流程
 * @retval None
 */
void ASRPRO_Process(void);

/* USER CODE BEGIN EFP */

/* ======================== UART 接收管理 ======================== */

extern volatile uint8_t  asrpro_rx_flag;    /* 接收完成标志 */
extern uint8_t           asrpro_rx_buf[];   /* 接收缓冲区 */
extern volatile uint16_t asrpro_rx_len;     /* 接收数据长度 */

/**
 * @brief  启动 USART3 中断接收
 */
void ASRPRO_StartReceive(void);

/**
 * @brief  等待接收完成
 * @param  timeout: 超时时间 (ms)
 * @retval 0=成功, 1=超时
 */
uint8_t ASRPRO_WaitReceive(uint32_t timeout);

/**
 * @brief  清除接收标志
 */
void ASRPRO_ClearRxFlag(void);

/**
 * @brief  通过 USART3 发送原始数据
 * @param  data: 数据指针
 * @param  len:  数据长度
 */
void ASRPRO_SendData(uint8_t *data, uint16_t len);

/**
 * @brief  通过 USART3 发送字符串
 * @param  str: 字符串指针
 */
void ASRPRO_SendString(const char *str);

/* USER CODE END EFP */

#ifdef __cplusplus
}
#endif

#endif /* __ASRPRO_H */

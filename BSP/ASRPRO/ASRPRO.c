/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ASRPRO.c
  * @brief   天问ASRPRO V2.0 语音模块驱动
  *          通过USART3与ASRPRO通信, 支持语音识别、TTS播报、屏幕语音导航
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "ASRPRO.h"
#include <string.h>
#include <stdio.h>

/* Private variables ---------------------------------------------------------*/
static ASRPRO_Handle_t asrpro_handle;
static ASRPRO_ScreenCmdCallback_t screen_cmd_callback = NULL;

/* UART 接收管理 */
volatile uint8_t  asrpro_rx_flag = ASRPRO_RX_IDLE;
uint8_t           asrpro_rx_buf[ASRPRO_RX_BUF_SIZE];
volatile uint16_t asrpro_rx_len = 0;
uint8_t           asrpro_rx_byte;  /* 单字节中断接收缓存 */

/* 屏幕命令回调 */

/* Private function prototypes -----------------------------------------------*/
static uint8_t ASRPRO_CalcChecksum(uint8_t *data, uint8_t len);
static uint8_t ASRPRO_ParseResponse(uint8_t *data, uint8_t len);

/* ========================================================================== */
/*                             初始化与基础功能                                 */
/* ========================================================================== */

/**
  * @brief 初始化ASRPRO模块
  * @retval 0=成功, 1=通信失败
  */
uint8_t ASRPRO_Init(void)
{
  /* 清零句柄 */
  memset(&asrpro_handle, 0, sizeof(ASRPRO_Handle_t));
  asrpro_handle.state = ASRPRO_STATE_IDLE;
  asrpro_handle.net_status = ASRPRO_NET_DISCONNECTED;

  /* 启动USART3接收 */
  ASRPRO_StartReceive();

  /* 查询ASRPRO状态, 验证通信 */
  if (ASRPRO_SendCmd(ASRPRO_CMD_QUERY_STATUS, NULL, 0) != 0)
  {
    return 1;
  }

  /* 等待应答 */
  if (ASRPRO_WaitReceive(ASRPRO_TIMEOUT_DEFAULT) != 0)
  {
    return 1;
  }

  return 0;
}

/**
  * @brief 计算校验和 (异或校验)
  * @param  data: 数据指针
  * @param  len:  数据长度
  * @retval 校验和
  */
static uint8_t ASRPRO_CalcChecksum(uint8_t *data, uint8_t len)
{
  uint8_t checksum = 0;
  for (uint8_t i = 0; i < len; i++)
  {
    checksum ^= data[i];
  }
  return checksum;
}

/* ========================================================================== */
/*                             指令发送功能                                     */
/* ========================================================================== */

/**
  * @brief 发送HEX指令到ASRPRO
  * @param  cmd:  指令码
  * @param  data: 附加数据 (可为NULL)
  * @param  len:  数据长度
  * @retval 0=成功, 1=发送失败
  *
  * 帧格式: [0xAA] [cmd] [len] [data...] [checksum] [0x55]
  */
uint8_t ASRPRO_SendCmd(uint8_t cmd, uint8_t *data, uint8_t len)
{
  uint8_t frame[ASRPRO_CMD_BUF_SIZE];
  uint8_t idx = 0;

  if (len > (ASRPRO_CMD_BUF_SIZE - 6))
  {
    return 1;  /* 数据过长 */
  }

  /* 组帧 */
  frame[idx++] = ASRPRO_FRAME_HEAD;   /* 帧头 */
  frame[idx++] = cmd;                  /* 指令 */
  frame[idx++] = len;                  /* 数据长度 */

  /* 附加数据 */
  if (data != NULL && len > 0)
  {
    memcpy(&frame[idx], data, len);
    idx += len;
  }

  /* 校验和 (从cmd到data末尾) */
  frame[idx++] = ASRPRO_CalcChecksum(&frame[1], 2 + len);

  /* 帧尾 */
  frame[idx++] = ASRPRO_FRAME_TAIL;

  /* 记录指令 */
  asrpro_handle.last_cmd = cmd;

  /* 清除接收标志并发送 */
  ASRPRO_ClearRxFlag();
  ASRPRO_SendData(frame, idx);

  return 0;
}

/**
  * @brief 发送文本指令到ASRPRO
  * @param  cmd_str: 指令字符串
  * @retval 0=成功, 1=失败
  *
  * 格式: "CMD:<指令>\r\n"
  */
uint8_t ASRPRO_SendTextCmd(const char *cmd_str)
{
  char buf[ASRPRO_CMD_BUF_SIZE];
  int len;

  if (cmd_str == NULL)
  {
    return 1;
  }

  len = snprintf(buf, sizeof(buf), "CMD:%s\r\n", cmd_str);
  if (len < 0 || len >= sizeof(buf))
  {
    return 1;
  }

  ASRPRO_ClearRxFlag();
  ASRPRO_SendString(buf);

  return 0;
}

/* ========================================================================== */
/*                             状态查询功能                                     */
/* ========================================================================== */

/**
  * @brief 获取ASRPRO当前状态
  * @retval ASRPRO_State_t 状态枚举
  */
ASRPRO_State_t ASRPRO_GetState(void)
{
  return asrpro_handle.state;
}

/**
  * @brief 获取识别结果
  * @param  buf: 结果缓冲区
  * @param  len: 结果长度指针 (输出)
  * @retval 0=有结果, 1=无结果
  */
uint8_t ASRPRO_GetResult(uint8_t *buf, uint8_t *len)
{
  if (asrpro_handle.result_len == 0)
  {
    return 1;
  }

  memcpy(buf, asrpro_handle.last_result, asrpro_handle.result_len);
  *len = asrpro_handle.result_len;

  /* 清除结果 */
  asrpro_handle.result_len = 0;
  memset(asrpro_handle.last_result, 0, ASRPRO_EVT_BUF_SIZE);

  return 0;
}

/* ========================================================================== */
/*                             控制功能                                         */
/* ========================================================================== */

/**
  * @brief 设置ASRPRO音量
  * @param  volume: 音量值 (0-100)
  * @retval 0=成功
  */
uint8_t ASRPRO_SetVolume(uint8_t volume)
{
  uint8_t vol = volume;
  if (vol > 100) vol = 100;
  return ASRPRO_SendCmd(ASRPRO_CMD_SET_VOLUME, &vol, 1);
}

/**
  * @brief 播放TTS语音
  * @param  text: 要播报的文本
  * @retval 0=成功
  */
uint8_t ASRPRO_PlayTTS(const char *text)
{
  if (text == NULL) return 1;
  uint8_t len = strlen(text);
  if (len > 120) len = 120;  /* 限制长度 */
  asrpro_handle.state = ASRPRO_STATE_PLAYING;
  return ASRPRO_SendCmd(ASRPRO_CMD_PLAY_TTS, (uint8_t *)text, len);
}

/**
  * @brief 按索引播放音频
  * @param  index: 音频索引号
  * @retval 0=成功
  */
uint8_t ASRPRO_PlayIndex(uint16_t index)
{
  uint8_t data[2];
  data[0] = (index >> 8) & 0xFF;   /* 高字节 */
  data[1] = index & 0xFF;          /* 低字节 */
  asrpro_handle.state = ASRPRO_STATE_PLAYING;
  return ASRPRO_SendCmd(ASRPRO_CMD_PLAY_INDEX, data, 2);
}

/* ========================================================================== */
/*                             网络检测功能                                     */
/* ========================================================================== */

/**
  * @brief 发起网络连通性检测
  * @retval ASRPRO_NET_xxx 网络状态
  */
uint8_t ASRPRO_NetCheck(void)
{
  asrpro_handle.state = ASRPRO_STATE_NET_CHECKING;

  if (ASRPRO_SendCmd(ASRPRO_CMD_NET_CHECK, NULL, 0) != 0)
  {
    asrpro_handle.state = ASRPRO_STATE_ERROR;
    return ASRPRO_NET_DISCONNECTED;
  }

  /* 等待网络检测结果 */
  if (ASRPRO_WaitReceive(ASRPRO_TIMEOUT_NET) != 0)
  {
    asrpro_handle.net_status = ASRPRO_NET_DISCONNECTED;
    asrpro_handle.state = ASRPRO_STATE_IDLE;
    return ASRPRO_NET_DISCONNECTED;
  }

  asrpro_handle.state = ASRPRO_STATE_IDLE;
  return asrpro_handle.net_status;
}

/**
  * @brief 查询当前网络状态
  * @retval ASRPRO_NET_xxx 网络状态
  */
uint8_t ASRPRO_GetNetStatus(void)
{
  return asrpro_handle.net_status;
}

/* ========================================================================== */
/*                             数据解析与处理                                   */
/* ========================================================================== */

/**
  * @brief 解析ASRPRO响应数据
  * @param  data: 接收数据
  * @param  len:  数据长度
  * @retval 0=成功解析, 1=解析失败
  */
static uint8_t ASRPRO_ParseResponse(uint8_t *data, uint8_t len)
{
  if (data == NULL || len < 4)
  {
    return 1;
  }

  /* 尝试HEX模式解析: [0xAA] [status] [len] [data...] [checksum] [0x55] */
  if (data[0] == ASRPRO_FRAME_HEAD && data[len - 1] == ASRPRO_FRAME_TAIL)
  {
    uint8_t status = data[1];
    uint8_t data_len = data[2];

    /* 校验验证 */
    uint8_t calc_chk = ASRPRO_CalcChecksum(&data[1], 2 + data_len);
    uint8_t recv_chk = data[3 + data_len];

    if (calc_chk != recv_chk)
    {
      return 1;  /* 校验错误 */
    }

    /* 根据最近发送的指令解析应答 */
    switch (asrpro_handle.last_cmd)
    {
      case ASRPRO_CMD_QUERY_STATUS:
        asrpro_handle.state = (status == ASRPRO_STATUS_OK) ?
                              ASRPRO_STATE_IDLE : ASRPRO_STATE_ERROR;
        break;

      case ASRPRO_CMD_GET_RESULT:
        if (status == ASRPRO_STATUS_OK && data_len > 0)
        {
          uint8_t copy_len = (data_len < ASRPRO_EVT_BUF_SIZE) ?
                             data_len : (ASRPRO_EVT_BUF_SIZE - 1);
          memcpy(asrpro_handle.last_result, &data[3], copy_len);
          asrpro_handle.result_len = copy_len;
          asrpro_handle.state = ASRPRO_STATE_IDLE;
        }
        break;

      case ASRPRO_CMD_NET_CHECK:
      case ASRPRO_CMD_NET_STATUS:
        if (data_len > 0)
        {
          asrpro_handle.net_status = data[3];
        }
        asrpro_handle.state = ASRPRO_STATE_IDLE;
        break;

      default:
        asrpro_handle.state = (status == ASRPRO_STATUS_OK) ?
                              ASRPRO_STATE_IDLE : ASRPRO_STATE_ERROR;
        break;
    }

    asrpro_handle.last_active_tick = HAL_GetTick();
    return 0;
  }

  /* 尝试文本模式解析: "ACK:xxx\r\n" 或 "EVT:xxx\r\n" */
  if (len >= 4)
  {
    /* 查找 "ACK:" 或 "EVT:" 前缀 */
    if (data[0] == 'A' && data[1] == 'C' && data[2] == 'K' && data[3] == ':')
    {
      /* ACK 响应 */
      uint8_t result_len = len - 4;
      if (result_len > 0 && result_len < ASRPRO_EVT_BUF_SIZE)
      {
        memcpy(asrpro_handle.last_result, &data[4], result_len);
        asrpro_handle.result_len = result_len;
      }
      asrpro_handle.state = ASRPRO_STATE_IDLE;
      asrpro_handle.last_active_tick = HAL_GetTick();
      return 0;
    }
    else if (data[0] == 'E' && data[1] == 'V' && data[2] == 'T' && data[3] == ':')
    {
      /* 事件上报 */
      uint8_t evt_len = len - 4;
      if (evt_len > 0 && evt_len < ASRPRO_EVT_BUF_SIZE)
      {
        memcpy(asrpro_handle.last_result, &data[4], evt_len);
        asrpro_handle.result_len = evt_len;
      }

      /* 判断事件类型 */
      if (evt_len >= 2)
      {
        uint8_t evt_type = data[4];
        switch (evt_type)
        {
          case ASRPRO_EVT_WAKE:
            asrpro_handle.state = ASRPRO_STATE_LISTENING;
            break;
          case ASRPRO_EVT_RECOGNIZE:
            asrpro_handle.state = ASRPRO_STATE_IDLE;
            break;
          case ASRPRO_EVT_TIMEOUT:
            asrpro_handle.state = ASRPRO_STATE_IDLE;
            break;
          default:
            break;
        }
      }

      asrpro_handle.last_active_tick = HAL_GetTick();
      return 0;
    }
  }

  return 1;  /* 无法解析 */
}

/**
  * @brief  注册屏幕命令回调函数
  * @param  cb: 回调函数指针
  */
void ASRPRO_RegisterScreenCmdCallback(ASRPRO_ScreenCmdCallback_t cb)
{
  screen_cmd_callback = cb;
}

/**
  * @brief ASRPRO数据处理函数 (在FreeRTOS任务中周期调用)
  * @note  优先检查屏幕导航命令, 非屏幕命令则走正常解析流程
  * @retval None
  */

void ASRPRO_Process(void)
{
  /* 检查是否有新数据 */
  if (asrpro_rx_flag == ASRPRO_RX_COMPLETE)
  {
    // extern UART_HandleTypeDef huart1;
    // HAL_UART_Transmit(&huart1, (uint8_t*)"[ASR] rx:", 9, 200);
    // HAL_UART_Transmit(&huart1, asrpro_rx_buf, asrpro_rx_len, 200);

    /* 优先检查是否为屏幕导航命令 */
    ASRPRO_ScreenCmd_t screen_cmd = ASRPRO_CheckScreenCommand();
    if (screen_cmd != ASRPRO_SCREEN_CMD_NONE)
    {
      // HAL_UART_Transmit(&huart1, (uint8_t*)" MATCH\r\n", 8, 200);
      /* 通过回调通知上层处理屏幕切换 */
      if (screen_cmd_callback != NULL)
      {
        screen_cmd_callback(screen_cmd);
      }
    }
    else
    {
      // HAL_UART_Transmit(&huart1, (uint8_t*)" no\r\n", 5, 200);
      /* 非屏幕命令, 走正常解析流程 */
      ASRPRO_ParseResponse(asrpro_rx_buf, asrpro_rx_len);
      ASRPRO_StartReceive();
    }
  }

  /* 超时检测: 如果长时间无响应, 恢复空闲状态 */
  if (asrpro_handle.state != ASRPRO_STATE_IDLE &&
      asrpro_handle.state != ASRPRO_STATE_ERROR)
  {
    if ((HAL_GetTick() - asrpro_handle.last_active_tick) > 5000)
    {
      asrpro_handle.state = ASRPRO_STATE_IDLE;
    }
  }
}

/* ======================== 屏幕语音导航实现 ======================== */

/**
 * @brief  检查是否有屏幕导航语音命令
 * @note   解析USART3接收缓冲区中的文本命令:
 *         "HOME\n"   → 返回主页面 (HomeScreen)
 *         "STUDY\n"  → 进入专注模式 (HomeScreen_1)
 *         "SLEEP\n"  → 进入助眠模式 (HomeScreen_2)
 *         命令被消费后自动清除接收缓冲区
 * @retval ASRPRO_ScreenCmd_t 命令类型
 */
ASRPRO_ScreenCmd_t ASRPRO_CheckScreenCommand(void)
{
    ASRPRO_ScreenCmd_t cmd = ASRPRO_SCREEN_CMD_NONE;

    if (asrpro_rx_flag != ASRPRO_RX_COMPLETE || asrpro_rx_len < 4)
    {
        return ASRPRO_SCREEN_CMD_NONE;
    }

    /* 去除尾部 \r\n, 获取有效长度 */
    uint16_t len = asrpro_rx_len;
    while (len > 0 && (asrpro_rx_buf[len - 1] == '\r' || asrpro_rx_buf[len - 1] == '\n'))
    {
        len--;
    }

    /* 匹配命令 */
    if (len == 4 && memcmp(asrpro_rx_buf, "HOME", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_HOME;
    }
    else if (len == 5 && memcmp(asrpro_rx_buf, "STUDY", 5) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_STUDY;
    }
    else if (len == 5 && memcmp(asrpro_rx_buf, "SLEEP", 5) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_SLEEP;
    }
    else if (len == 5 && memcmp(asrpro_rx_buf, "TIMER", 5) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_TIMER;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "MORE", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_MORE;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "TEMP", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_TEMP;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "BRON", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_BRON;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "BROF", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_BROF;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "HLTH", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_HLTH;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "PTON", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_PTON;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "PTOF", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_PTOF;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "FTON", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_FTON;
    }
    else if (len == 4 && memcmp(asrpro_rx_buf, "FTOF", 4) == 0)
    {
        cmd = ASRPRO_SCREEN_CMD_FTOF;
    }

    /* 如果匹配到命令, 消费数据并重新开始接收 */
    if (cmd != ASRPRO_SCREEN_CMD_NONE)
    {
        ASRPRO_StartReceive();
    }

    return cmd;
}

/* ======================== UART 接收管理实现 ======================== */

extern UART_HandleTypeDef huart3;

void ASRPRO_StartReceive(void)
{
    asrpro_rx_flag = ASRPRO_RX_IDLE;
    asrpro_rx_len = 0;
    HAL_UART_Receive_IT(&huart3, &asrpro_rx_byte, 1);
}

uint8_t ASRPRO_WaitReceive(uint32_t timeout)
{
    uint32_t start = HAL_GetTick();
    while (asrpro_rx_flag != ASRPRO_RX_COMPLETE)
    {
        if ((HAL_GetTick() - start) > timeout) return 1;
        HAL_Delay(1);
    }
    return 0;
}

void ASRPRO_ClearRxFlag(void)
{
    asrpro_rx_flag = ASRPRO_RX_IDLE;
    asrpro_rx_len = 0;
}

void ASRPRO_SendData(uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(&huart3, data, len, 500);
}

void ASRPRO_SendString(const char *str)
{
    HAL_UART_Transmit(&huart3, (uint8_t *)str, strlen(str), 500);
}

/**
 * @brief  USART3 接收完成回调 (在 stm32h7xx_it.c 的 USART3_IRQHandler 中调用)
 */
void ASRPRO_RxCpltCallback(void)
{
    if (asrpro_rx_len < ASRPRO_RX_BUF_SIZE - 1)
    {
        asrpro_rx_buf[asrpro_rx_len++] = asrpro_rx_byte;
        asrpro_rx_buf[asrpro_rx_len] = 0;
    }

    /* 检测换行符作为接收完成标志 */
    if (asrpro_rx_byte == '\n')
    {
        asrpro_rx_flag = ASRPRO_RX_COMPLETE;
    }

    /* 继续接收下一个字节 */
    HAL_UART_Receive_IT(&huart3, &asrpro_rx_byte, 1);
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

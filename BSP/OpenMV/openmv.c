// openmv.c - OpenMV 摄像头通信模块
#include "openmv.h"
#include "../USART/USART_Test.h"

static UART_HandleTypeDef *openmv_huart;
static osMutexId_t openmv_mutex;

/* 接收缓冲区和单字节缓存 */
static OpenMV_RxBuffer_t openmv_rx_buf;
volatile uint8_t openmv_rx_byte;

/* OpenMV 结果缓存 */
static OpenMV_Result_t openmv_result = { .fatigue_state = 0, .posture_state = 0, .updated = 0 };

/**
 * @brief  初始化 OpenMV 通信模块
 * @param  huart: UART 句柄 (UART7)
 */
void OpenMV_Init(UART_HandleTypeDef *huart)
{
    openmv_huart = huart;
    const osMutexAttr_t attr = { .name = "openmv_mutex" };
    openmv_mutex = osMutexNew(&attr);

    /* 清空接收缓冲区 */
    openmv_rx_buf.head = 0;
    openmv_rx_buf.tail = 0;

    /* 启动 UART7 接收中断 */
    HAL_UART_Receive_IT(huart, &openmv_rx_byte, 1);
}

/**
 * @brief  获取接收缓冲区指针
 */
OpenMV_RxBuffer_t* OpenMV_GetRxBuffer(void)
{
    return &openmv_rx_buf;
}

/**
 * @brief  UART7 接收完成回调 — 由统一 HAL_UART_RxCpltCallback 调用
 */
void OpenMV_RxCpltCallback(UART_HandleTypeDef *huart)
{
    uint16_t next = (openmv_rx_buf.head + 1) % OPENMV_RX_BUF_SIZE;
    if (next != openmv_rx_buf.tail)
    {
        openmv_rx_buf.data[openmv_rx_buf.head] = openmv_rx_byte;
        openmv_rx_buf.head = next;
    }
    HAL_UART_Receive_IT(huart, &openmv_rx_byte, 1);
}

/**
 * @brief  发送命令帧给 OpenMV
 * @param  cmd: 命令码
 * @note   帧格式: AA BB 01 [CMD] SUM 55
 *         SUM = HEAD1 + HEAD2 + LEN + DATA[0]
 */
void OpenMV_SendCmd(uint8_t cmd)
{
    uint8_t frame[6];
    frame[0] = OPENMV_FRAME_HEAD1;  // 0xAA
    frame[1] = OPENMV_FRAME_HEAD2;  // 0xBB
    frame[2] = 0x01;                // 数据长度 = 1
    frame[3] = cmd;                 // 命令码
    frame[4] = (frame[0] + frame[1] + frame[2] + frame[3]) & 0xFF;  // 校验和
    frame[5] = OPENMV_FRAME_TAIL;   // 0x55

    if (osMutexAcquire(openmv_mutex, 10) == osOK)
    {
        HAL_StatusTypeDef ret = HAL_UART_Transmit(openmv_huart, frame, sizeof(frame), 100);
        osMutexRelease(openmv_mutex);

        /* Debug: print send result via USART1 */
        // char dbg[80];
        // int len = snprintf(dbg, sizeof(dbg),
        //                    "[OpenMV] SendCmd 0x%02X ret=%d frame: %02X %02X %02X %02X %02X %02X\r\n",
        //                    cmd, ret, frame[0], frame[1], frame[2], frame[3], frame[4], frame[5]);
        // HAL_UART_Transmit(&huart1, (uint8_t *)dbg, len, HAL_MAX_DELAY);
    }
    else
    {
        // char dbg[] = "[OpenMV] SendCmd MUTEX TIMEOUT\r\n";
        // HAL_UART_Transmit(&huart1, (uint8_t *)dbg, sizeof(dbg)-1, HAL_MAX_DELAY);
    }
}

/**
 * @brief  启动 OpenMV 姿态检测
 */
void OpenMV_Start(void)
{
    OpenMV_SendCmd(OPENMV_CMD_START);
}

/**
 * @brief  停止 OpenMV 姿态检测
 */
void OpenMV_Stop(void)
{
    OpenMV_SendCmd(OPENMV_CMD_STOP);
}

/**
 * @brief  开启 OpenMV 疲劳检测
 */
void OpenMV_FatigueOn(void)
{
    OpenMV_SendCmd(OPENMV_CMD_FATIGUE);
}

/**
 * @brief  切换到人脸跟踪模式
 */
void OpenMV_TrackMode(void)
{
    OpenMV_SendCmd(OPENMV_CMD_TRACK);
}

/**
 * @brief  开启 OpenMV 坐姿识别
 */
void OpenMV_PostureOn(void)
{
    OpenMV_SendCmd(OPENMV_CMD_POSTURE);
}

/**
 * @brief  获取 OpenMV 结果指针
 */
OpenMV_Result_t* OpenMV_GetResult(void)
{
    return &openmv_result;
}

/**
 * @brief  解析 OpenMV 发来的结果帧
 * @note   帧格式: AA BB 02 [type] [value] SUM 55
 *         type=0x10 → fatigue value
 *         type=0x11 → posture value
 *         从接收环形缓冲区中搜索完整帧
 */
void OpenMV_ParseResult(void)
{
    OpenMV_RxBuffer_t *rx = &openmv_rx_buf;

    while (rx->head != rx->tail)
    {
        /* 搜索帧头 AA BB */
        if (rx->data[rx->tail] != OPENMV_FRAME_HEAD1)
        {
            rx->tail = (rx->tail + 1) % OPENMV_RX_BUF_SIZE;
            continue;
        }

        /* 检查缓冲区是否有足够字节: HEAD1 HEAD2 LEN DATA[2] SUM TAIL = 7字节 */
        uint16_t avail = (rx->head - rx->tail + OPENMV_RX_BUF_SIZE) % OPENMV_RX_BUF_SIZE;
        if (avail < 7)
            break;

        uint16_t idx = rx->tail;
        uint8_t b0 = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // HEAD1
        uint8_t b1 = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // HEAD2
        uint8_t len = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // LEN
        uint8_t d0 = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // type
        uint8_t d1 = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // value
        uint8_t sum = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // checksum
        uint8_t tail = rx->data[idx]; idx = (idx + 1) % OPENMV_RX_BUF_SIZE; // TAIL

        /* 验证帧头、长度、校验和、帧尾 */
        uint8_t calc_sum = (b0 + b1 + len + d0 + d1) & 0xFF;
        if (b1 == OPENMV_FRAME_HEAD2 && len == 0x02 &&
            sum == calc_sum && tail == OPENMV_FRAME_TAIL)
        {
            /* 有效帧 */
            if (d0 == OPENMV_RES_FATIGUE)
            {
                openmv_result.fatigue_state = d1;
                openmv_result.updated = 1;
            }
            else if (d0 == OPENMV_RES_POSTURE)
            {
                openmv_result.posture_state = d1;
                openmv_result.updated = 1;
            }
            rx->tail = idx;  /* 消费已解析的帧 */
        }
        else
        {
            /* 无效帧, 跳过一个字节继续搜索 */
            rx->tail = (rx->tail + 1) % OPENMV_RX_BUF_SIZE;
        }
    }
}

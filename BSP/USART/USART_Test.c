#include "./BSP/USART/USART_Test.h"
#include "./BSP/LD2410/ld2410.h"
#include "./BSP/WIFI/ESP32C3.h"
#include "./BSP/OpenMV/openmv.h"

/* ==================== UART 回调外部依赖 ==================== */
/* ESP32C3 接收 */
extern uint8_t            esp_rx_byte;
extern osMessageQueueId_t espRxQueueHandle;
extern UART_HandleTypeDef huart2;

/* ASRPRO 接收 */
extern uint8_t            asrpro_rx_byte;
extern UART_HandleTypeDef huart3;
extern void               ASRPRO_RxCpltCallback(void);

/* USART1 接收 */
extern void               USART1_RxCallback(void);
extern void               USART1_StartReceive(void);

/* OpenMV 接收 (UART7) */
extern volatile uint8_t   openmv_rx_byte;

/* ==================== UART 回调（中断上下文） ==================== */

/**
 * @brief  UART 接收完成回调（重写 HAL __weak 默认实现）
 *         统一处理所有 UART 的接收中断
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        osMessageQueuePut(espRxQueueHandle, &esp_rx_byte, 0, 0);
        HAL_UART_Receive_IT(&huart2, &esp_rx_byte, 1);
    }
    else if (huart->Instance == USART1)
    {
        USART1_RxCallback();
    }
    else if (huart->Instance == USART3)
    {
        ASRPRO_RxCpltCallback();
    }
    else if (huart->Instance == USART6)
    {
        LD2410_RxCpltCallback(huart);
    }
    else if (huart->Instance == UART7)
    {
        OpenMV_RxCpltCallback(huart);
    }
}

/**
 * @brief  UART 错误回调（重写 HAL __weak 默认实现）
 *         清除错误标志并重新开启接收，防止接收卡死
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        HAL_UART_Receive_IT(&huart2, &esp_rx_byte, 1);
    }
    else if (huart->Instance == USART3)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        HAL_UART_Receive_IT(&huart3, &asrpro_rx_byte, 1);
    }
    else if (huart->Instance == USART1)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        USART1_StartReceive();
    }
    else if (huart->Instance == USART6)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        LD2410_StartReceive();
    }
    else if (huart->Instance == UART7)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        HAL_UART_Receive_IT(&huart7, &openmv_rx_byte, 1);
    }
}

/**
 * @brief  串口格式化发送函数，功能类似printf
 * @param  format: 格式化字符串，支持printf格式
 * @retval None
 * @note   自动附加回车换行，发送完成后等待发送完成
 */
void uart_send(const char *format, ...)
{
#if 1  /* ── 全局调试静默, MQTT 日志走 onenet_log 独立通道 ── */
    char str[128];
    va_list args;
    va_start(args, format);
    vsnprintf(str, sizeof(str), format, args);
    va_end(args);

    int len = strlen(str);
    if (len > 0 && osMutexAcquire(uartTxMutexHandle, osWaitForever) == osOK)
    {
        HAL_UART_Transmit(&huart1, (uint8_t *)str, len, HAL_MAX_DELAY);
        osMutexRelease(uartTxMutexHandle);
    }
#endif
}

/**
 * @brief  串口发送原始数据，无格式化
 * @param  data: 要发送的数据缓冲区
 * @param  len: 数据长度
 * @retval None
 */
void uart_send_raw(uint8_t *data, uint16_t len)
{
    if (osMutexAcquire(uartTxMutexHandle, 10) == osOK)
    {
        HAL_UART_Transmit(&huart1, data, len, HAL_MAX_DELAY);
        osMutexRelease(uartTxMutexHandle);
    }
}

/**
 * @brief  串口打印字符串 (原有函数保留)
 * @param  str: 要发送的字符串
 * @retval None
 */
void UartPrint(const char *str)
{
    if (osMutexAcquire(uartTxMutexHandle, 10) == osOK)
    {
        HAL_UART_Transmit(&huart1,
                          (uint8_t *)str,
                          strlen(str),
                          HAL_MAX_DELAY);
        osMutexRelease(uartTxMutexHandle);
    }
}

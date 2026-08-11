/**
 * @file    ESP32C3.c
 * @brief   ESP32C3 AT 固件驱动（FreeRTOS 版）
 *          通过 USART2 (PD3=CTS, PD4=RTS, PD5=TX, PD6=RX) 与 ESP32C3-MiniH4 通信
 * @note    基于 ESP-AT 官方指令集，参考 Espressif 文档
 *          https://docs.espressif.com/projects/esp-at/zh_CN/latest/
 */

#include "main.h"          /* 必须在最前面，获取 HAL 定义 */
#include "ESP32C3.h"

/* 外部变量（定义在 freertos.c 和 usart.c 中，ESP32C3.h 中已有 extern 声明，
   此处再次声明确保编译器识别） */
extern UART_HandleTypeDef   huart2;
extern osMessageQueueId_t   espRxQueueHandle;
extern osMutexId_t          espTxMutexHandle;

/* ======================== 内部变量 ======================== */

uint8_t  esp_rx_byte;                                   /* UART 中断单字节接收缓存 */
static char     esp_response_buf[ESP_RX_BUF_SIZE];     /* 完整响应缓冲区 */
static volatile uint16_t esp_resp_index = 0;           /* 响应缓冲区写入位置 */
static volatile uint8_t  esp_resp_ready = 0;           /* 响应就绪标志 (收到完整行) */

/* 用于通知等待任务的信号量 */
static osSemaphoreId_t espRespSemHandle;

/* 数据存储 */
static ESP_DataStore_t esp_data_store;

/* ======================== 内部工具函数 ======================== */

/**
 * @brief  清空响应缓冲区
 */
void ESP_ClearResponse(void)
{
    esp_resp_index = 0;
    esp_resp_ready = 0;
    memset(esp_response_buf, 0, ESP_RX_BUF_SIZE);
}

/**
 * @brief  通过 UART 发送带 \r\n 的 AT 指令（线程安全）
 * @param  cmd: 指令字符串（不含 \r\n）
 */
static void ESP_SendCmdInternal(const char *cmd)
{
    char buf[ESP_TX_BUF_SIZE];
    uint16_t len = strlen(cmd);

    if (len + 2 >= ESP_TX_BUF_SIZE) return;  /* 防止溢出 */

    memcpy(buf, cmd, len);
    buf[len]     = '\r';
    buf[len + 1] = '\n';
    buf[len + 2] = '\0';

    if (osMutexAcquire(espTxMutexHandle, 100) == osOK)
    {
        HAL_UART_Transmit(&huart2, (uint8_t *)buf, len + 2, 500);
        osMutexRelease(espTxMutexHandle);
    }
}

/**
 * @brief  在响应缓冲区中查找期望的字符串
 * @param  expected: 期望的字符串
 * @retval 1=找到, 0=未找到
 */
static uint8_t ESP_FindInResponse(const char *expected)
{
    if (esp_resp_index == 0) return 0;
    return (strstr(esp_response_buf, expected) != NULL) ? 1 : 0;
}

/**
 * @brief  等待响应就绪并匹配期望字符串
 * @param  expected: 期望的响应关键字
 * @param  timeout_ms: 超时时间
 * @retval ESP_OK / ESP_ERR_TIMEOUT / ESP_ERR_AT_FAIL
 */
static uint8_t ESP_WaitAndMatch(const char *expected, uint32_t timeout_ms)
{
    uint32_t start = osKernelGetTickCount();

    while ((osKernelGetTickCount() - start) < timeout_ms)
    {
        /* 等待新行到达（信号量由 ISR 释放） */
        if (osSemaphoreAcquire(espRespSemHandle, 100) == osOK)
        {
            /* 检查是否收到 ERROR */
            if (ESP_FindInResponse("ERROR"))
            {
                return ESP_ERR_AT_FAIL;
            }
            /* 检查是否匹配期望的字符串 */
            if (ESP_FindInResponse(expected))
            {
                return ESP_OK;
            }
            /* 如果收到 "FAIL" 也算失败 */
            if (ESP_FindInResponse("FAIL"))
            {
                return ESP_ERR_AT_FAIL;
            }
        }
    }
    return ESP_ERR_TIMEOUT;
}

/**
 * @brief  等待响应就绪（多行模式，持续收集直到超时或匹配）
 * @param  expected: 期望的关键字
 * @param  timeout_ms: 超时
 * @retval ESP_OK / ESP_ERR_TIMEOUT / ESP_ERR_AT_FAIL
 */
static uint8_t ESP_WaitMultiLine(const char *expected, uint32_t timeout_ms)
{
    uint32_t start = osKernelGetTickCount();

    while ((osKernelGetTickCount() - start) < timeout_ms)
    {
        if (osSemaphoreAcquire(espRespSemHandle, 200) == osOK)
        {
            if (ESP_FindInResponse("ERROR") || ESP_FindInResponse("FAIL"))
            {
                return ESP_ERR_AT_FAIL;
            }
            if (ESP_FindInResponse(expected))
            {
                return ESP_OK;
            }
        }
    }
    return ESP_ERR_TIMEOUT;
}

/**
 * @brief  解析响应中的引号内字符串
 * @param  response: 响应文本
 * @param  keyword:  关键字（如 "STAIP"）
 * @param  out_buf:  输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval 1=成功, 0=失败
 */
static uint8_t ESP_ParseQuotedString(const char *response, const char *keyword,
                                      char *out_buf, uint16_t buf_size)
{
    char *pos = strstr(response, keyword);
    if (!pos) return 0;

    pos = strchr(pos, '"');
    if (!pos) return 0;
    pos++;  /* 跳过开头的引号 */

    char *end = strchr(pos, '"');
    if (!end) return 0;

    uint16_t len = end - pos;
    if (len >= buf_size) len = buf_size - 1;

    memcpy(out_buf, pos, len);
    out_buf[len] = '\0';
    return 1;
}

/* ======================== ESP32C3 接收处理任务 ======================== */

/**
 * @brief  ESP32C3 接收处理任务（在 freertos.c 中创建）
 *         从队列中取字节，按行组装响应，通知等待的任务
 */
void ESP_RxTask(void *argument)
{
    uint8_t byte;

    /* 开启 UART 中断接收（每次 1 字节） */
    HAL_UART_Receive_IT(&huart2, &esp_rx_byte, 1);

    for (;;)
    {
        /* 从队列中取一个字节（阻塞等待） */
        if (osMessageQueueGet(espRxQueueHandle, &byte, NULL, osWaitForever) == osOK)
        {
            /* 存入响应缓冲区 */
            if (esp_resp_index < ESP_RX_BUF_SIZE - 1)
            {
                esp_response_buf[esp_resp_index++] = (char)byte;
                esp_response_buf[esp_resp_index] = '\0';
            }

            /* 遇到换行符表示一行结束 */
            if (byte == '\n')
            {
                esp_resp_ready = 1;

                /* 释放信号量通知等待的任务 */
                osSemaphoreRelease(espRespSemHandle);
            }
        }
    }
}

/* ======================== 公共 API 实现 ======================== */

/* ---------- 初始化与基础指令 ---------- */

void ESP_Init(void)
{
    /* 创建信号量 */
    const osSemaphoreAttr_t sem_attr = { .name = "espRespSem" };
    espRespSemHandle = osSemaphoreNew(1, 0, &sem_attr);

    ESP_ClearResponse();
}

void ESP_SendRaw(const char *cmd)
{
    ESP_SendCmdInternal(cmd);
}

uint8_t ESP_SendCmd(const char *cmd, const char *expected, uint32_t timeout_ms)
{
    ESP_ClearResponse();
    ESP_SendCmdInternal(cmd);
    return ESP_WaitAndMatch(expected, timeout_ms);
}

uint8_t ESP_SendQuery(const char *cmd)
{
    return ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_SHORT);
}

const char *ESP_GetResponse(void)
{
    return esp_response_buf;
}

uint8_t ESP_TestAT(void)
{
    for (uint8_t i = 0; i < 3; i++)
    {
        if (ESP_SendCmd("AT", "OK", ESP_TIMEOUT_SHORT) == ESP_OK)
        {
            return ESP_OK;
        }
        osDelay(500);
    }
    return ESP_ERR_AT_FAIL;
}

uint8_t ESP_Reset(void)
{
    uint8_t ret = ESP_SendCmd("AT+RST", "ready", ESP_TIMEOUT_MEDIUM);
    if (ret != ESP_OK)
    {
        /* 某些固件版本返回 "ready"，某些无响应，等待重启 */
        osDelay(2000);
        return ESP_TestAT();
    }
    return ret;
}

uint8_t ESP_Restore(void)
{
    uint8_t ret = ESP_SendCmd("AT+RESTORE", "ready", ESP_TIMEOUT_MEDIUM);
    osDelay(2000);
    return ret;
}

uint8_t ESP_GetVersion(char *buf, uint16_t buf_size)
{
    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+GMR");

    if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) == ESP_OK)
    {
        uint16_t copy_len = esp_resp_index;
        if (copy_len >= buf_size) copy_len = buf_size - 1;
        memcpy(buf, esp_response_buf, copy_len);
        buf[copy_len] = '\0';
        return ESP_OK;
    }
    return ESP_ERR_TIMEOUT;
}

void ESP_EchoOff(void)
{
    ESP_SendCmd("ATE0", "OK", ESP_TIMEOUT_SHORT);
}

/* ---------- WiFi 功能 ---------- */

uint8_t ESP_WiFi_SetMode(uint8_t mode)
{
    char cmd[32];
    sprintf(cmd, "AT+CWMODE=%d", mode);
    return ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_SHORT);
}

uint8_t ESP_WiFi_Connect(const char *ssid, const char *password)
{
    char cmd[ESP_TX_BUF_SIZE];
    uint32_t start;

    if (ssid == NULL || password == NULL) return ESP_ERR_PARAM;

    /* 确保在 Station 模式 */
    ESP_WiFi_SetMode(ESP_WIFI_MODE_STA);

    sprintf(cmd, "AT+CWJAP=\"%s\",\"%s\"", ssid, password);
    ESP_ClearResponse();
    ESP_SendCmdInternal(cmd);

    /* ESP-AT 3.x 固件连接成功时可能返回:
     * 1) "WIFI GOT IP" + "OK" (标准格式)
     * 2) 仅 "OK" (某些固件版本)
     * 因此需要同时检查两种情况 */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < ESP_TIMEOUT_LONG)
    {
        if (osSemaphoreAcquire(espRespSemHandle, 200) == osOK)
        {
            /* 检查错误 */
            if (ESP_FindInResponse("ERROR") || ESP_FindInResponse("FAIL"))
            {
                return ESP_ERR_AT_FAIL;
            }
            /* 检查连接成功标志 */
            if (ESP_FindInResponse("WIFI GOT IP") || ESP_FindInResponse("OK"))
            {
                return ESP_OK;
            }
        }
    }
    return ESP_ERR_TIMEOUT;
}

uint8_t ESP_WiFi_Disconnect(void)
{
    return ESP_SendCmd("AT+CWQAP", "OK", ESP_TIMEOUT_SHORT);
}

uint8_t ESP_WiFi_ScanAP(ESP_APInfo_t *results, uint8_t max_count, uint8_t *actual_count)
{
    if (results == NULL || actual_count == NULL) return ESP_ERR_PARAM;
    *actual_count = 0;

    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+CWLAP");

    if (ESP_WaitMultiLine("OK", ESP_TIMEOUT_LONG) != ESP_OK)
    {
        return ESP_ERR_TIMEOUT;
    }

    /* 解析 +CWLAP:(<ecn>,<ssid>,<rssi>,<mac>,<channel>) 格式 */
    char *ptr = esp_response_buf;
    uint8_t count = 0;

    while (count < max_count)
    {
        char *lap_start = strstr(ptr, "+CWLAP:(");
        if (!lap_start) break;

        /* 跳过 "+CWLAP:(" */
        lap_start += 8;

        /* 解析 ecn */
        results[count].enc_type = (uint8_t)atoi(lap_start);

        /* 找到第一个引号后的 ssid */
        char *ssid_start = strchr(lap_start, '"');
        if (!ssid_start) { ptr = lap_start; continue; }
        ssid_start++;

        char *ssid_end = strchr(ssid_start, '"');
        if (!ssid_end) { ptr = lap_start; continue; }

        uint16_t ssid_len = ssid_end - ssid_start;
        if (ssid_len >= 64) ssid_len = 63;
        memcpy(results[count].ssid, ssid_start, ssid_len);
        results[count].ssid[ssid_len] = '\0';

        /* 找到 rssi（ssid 后面的逗号+数字） */
        char *rssi_start = strchr(ssid_end + 1, ',');
        if (!rssi_start) { ptr = ssid_end; continue; }
        rssi_start++;
        results[count].rssi = (int8_t)atoi(rssi_start);

        /* 找到 mac */
        char *mac_start = strchr(rssi_start, '"');
        if (!mac_start) { ptr = rssi_start; continue; }
        mac_start++;
        char *mac_end = strchr(mac_start, '"');
        if (!mac_end) { ptr = mac_start; continue; }

        uint16_t mac_len = mac_end - mac_start;
        if (mac_len >= 18) mac_len = 17;
        memcpy(results[count].mac, mac_start, mac_len);
        results[count].mac[mac_len] = '\0';

        /* 找到 channel */
        char *ch_start = strchr(mac_end + 1, ',');
        if (ch_start) {
            ch_start++;
            results[count].channel = (uint8_t)atoi(ch_start);
        }

        count++;
        ptr = mac_end;
    }

    *actual_count = count;
    return ESP_OK;
}

uint8_t ESP_WiFi_GetIP(char *ip_buf)
{
    if (ip_buf == NULL) return ESP_ERR_PARAM;

    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+CIFSR");

    /* AT+CIFSR 响应格式:
     * +CIFSR:STAIP,"x.x.x.x"
     * +CIFSR:STAMAC,"xx:xx:xx:xx:xx:xx"
     * OK
     * 需要等待完整的 STAIP 行（包含结尾引号） */
    uint32_t start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < ESP_TIMEOUT_SHORT)
    {
        if (osSemaphoreAcquire(espRespSemHandle, 100) == osOK)
        {
            /* 检查是否收到完整的 IP 地址行（包含结尾引号） */
            if (ESP_FindInResponse("STAIP,\"") && ESP_ParseQuotedString(esp_response_buf, "STAIP", ip_buf, 16))
            {
                return ESP_OK;
            }
            /* 检查错误 */
            if (ESP_FindInResponse("ERROR") || ESP_FindInResponse("FAIL"))
            {
                return ESP_ERR_AT_FAIL;
            }
        }
    }
    return ESP_ERR_TIMEOUT;
}

uint8_t ESP_WiFi_GetMAC(char *mac_buf)
{
    if (mac_buf == NULL) return ESP_ERR_PARAM;

    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+CIPSTAMAC");

    if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) == ESP_OK)
    {
        if (ESP_ParseQuotedString(esp_response_buf, "CIPSTAMAC", mac_buf, 18))
        {
            return ESP_OK;
        }
    }
    return ESP_ERR_TIMEOUT;
}

uint8_t ESP_WiFi_SetAutoConn(uint8_t enable)
{
    char cmd[32];
    sprintf(cmd, "AT+CWAUTOCONN=%d", enable);
    return ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_SHORT);
}

uint8_t ESP_WiFi_GetState(uint8_t *state, char *ssid)
{
    if (state == NULL) return ESP_ERR_PARAM;

    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+CWSTATE");

    if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) == ESP_OK)
    {
        /* +CWSTATE:<state>,<ssid> */
        char *ptr = strstr(esp_response_buf, "+CWSTATE:");
        if (ptr)
        {
            ptr += 9;
            *state = (uint8_t)atoi(ptr);

            if (ssid != NULL)
            {
                char *ssid_start = strchr(ptr, '"');
                if (ssid_start)
                {
                    ssid_start++;
                    char *ssid_end = strchr(ssid_start, '"');
                    if (ssid_end)
                    {
                        uint16_t len = ssid_end - ssid_start;
                        if (len >= 64) len = 63;
                        memcpy(ssid, ssid_start, len);
                        ssid[len] = '\0';
                    }
                }
            }
            return ESP_OK;
        }
    }
    return ESP_ERR_TIMEOUT;
}

uint8_t ESP_WiFi_SetIP(const char *ip, const char *gateway, const char *netmask)
{
    char cmd[ESP_TX_BUF_SIZE];

    if (ip == NULL) return ESP_ERR_PARAM;

    if (gateway != NULL && netmask != NULL)
    {
        sprintf(cmd, "AT+CIPSTA=\"%s\",\"%s\",\"%s\"", ip, gateway, netmask);
    }
    else
    {
        sprintf(cmd, "AT+CIPSTA=\"%s\"", ip);
    }
    return ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_SHORT);
}

/* ---------- 通用工具 ---------- */

uint8_t ESP_SetBaudrate(uint32_t baudrate)
{
    char cmd[64];
    sprintf(cmd, "AT+UART_CUR=%d,8,1,0,0", (int)baudrate);
    return ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_SHORT);
}

uint8_t ESP_GetSysRAM(uint32_t *free_bytes)
{
    if (free_bytes == NULL) return ESP_ERR_PARAM;

    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+SYSRAM");

    if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) == ESP_OK)
    {
        /* +SYSRAM:<free_bytes> */
        char *ptr = strstr(esp_response_buf, "+SYSRAM:");
        if (ptr)
        {
            ptr += 8;
            *free_bytes = (uint32_t)atoi(ptr);
            return ESP_OK;
        }
    }
    return ESP_ERR_TIMEOUT;
}

/* ======================== HTTP 调试回调 ======================== */

static void (*http_debug_cb)(const char *msg) = NULL;

/**
 * @brief  注册 HTTP 调试输出回调（在 freertos.c 中调用）
 * @param  cb: 调试输出函数（如 Debug_Print）
 */
void ESP_HTTP_SetDebugCallback(void (*cb)(const char *msg))
{
    http_debug_cb = cb;
}

static void http_dbg(const char *msg)
{
    if (http_debug_cb) http_debug_cb(msg);
}

/* ======================== HTTP 网络功能 ======================== */

/**
 * @brief  建立 TCP 连接
 * @param  host: 主机名
 * @param  port: 端口号
 * @retval ESP_OK=成功
 */
static uint8_t ESP_TCP_Connect(const char *host, uint16_t port)
{
    char cmd[ESP_TX_BUF_SIZE];
    uint8_t ret;

    sprintf(cmd, "AT+CIPSTART=\"TCP\",\"%s\",%d", host, port);
    http_dbg("[TCP] Connecting...\r\n");

    ESP_ClearResponse();
    ESP_SendCmdInternal(cmd);
    ret = ESP_WaitMultiLine("CONNECT", ESP_TIMEOUT_LONG);

    if (ret == ESP_OK)
    {
        http_dbg("[TCP] Connected OK\r\n");
    }
    else if (ret == ESP_ERR_AT_FAIL)
    {
        http_dbg("[TCP] CONNECT failed (ERROR/CLOSED)\r\n");
    }
    else
    {
        http_dbg("[TCP] CONNECT timeout\r\n");
    }

    return ret;
}

/**
 * @brief  关闭 TCP 连接
 */
static void ESP_TCP_Close(void)
{
    ESP_SendCmd("AT+CIPCLOSE", "OK", ESP_TIMEOUT_SHORT);
}

/**
 * @brief  发送 HTTP GET 请求并获取响应体
 * @param  host:      主机名
 * @param  path:      URL 路径
 * @param  out_buf:   响应体输出缓冲区
 * @param  buf_size:  缓冲区大小
 * @param  out_len:   实际响应体长度输出
 * @retval ESP_OK=成功
 */
static uint8_t ESP_HTTP_Get(const char *host, const char *path,
                            char *out_buf, uint16_t buf_size, uint16_t *out_len)
{
    char http_req[ESP_TX_BUF_SIZE];
    uint32_t start;
    const char *body_start;
    uint16_t body_len;

    /* 构造 HTTP GET 请求 */
    sprintf(http_req,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Connection: close\r\n"
        "\r\n",
        path, host);

    /* 发送数据长度 */
    char send_cmd[32];
    sprintf(send_cmd, "AT+CIPSEND=%d", (int)strlen(http_req));

    {
        char dbg[64];
        sprintf(dbg, "[HTTP] Req len=%d\r\n", (int)strlen(http_req));
        http_dbg(dbg);
    }

    ESP_ClearResponse();
    ESP_SendCmdInternal(send_cmd);

    http_dbg("[HTTP] Waiting for '>' prompt...\r\n");

    /* 等待 '>' 提示符
     * 注意: '>' 不带换行符，UART 任务不会释放信号量，
     *       需要直接轮询响应缓冲区 */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < 5000)
    {
        /* 直接检查响应缓冲区中是否有 '>' */
        if (ESP_FindInResponse(">"))
        {
            http_dbg("[HTTP] Got '>' prompt\r\n");
            break;
        }
        /* 也检查错误 */
        if (ESP_FindInResponse("ERROR") || ESP_FindInResponse("FAIL"))
        {
            char dbg[96];
            sprintf(dbg, "[HTTP] CIPSEND error! buf[%d]\r\n", esp_resp_index);
            http_dbg(dbg);
            return ESP_ERR_AT_FAIL;
        }
        /* 每 500ms 打印一次缓冲区状态 */
        {
            uint32_t elapsed = osKernelGetTickCount() - start;
            if (elapsed > 0 && (elapsed % 500) < 60)
            {
                char dbg[64];
                sprintf(dbg, "[HTTP] Waiting... buf[%d]\r\n", esp_resp_index);
                http_dbg(dbg);
            }
        }
        osDelay(50);  /* 短暂延时避免忙等 */
    }

    /* 检查是否因为超时退出 */
    if ((osKernelGetTickCount() - start) >= 5000)
    {
        /* 超时，打印缓冲区内容用于调试 */
        char dbg[128];
        sprintf(dbg, "[HTTP] Timeout! buf[%d]:\r\n", esp_resp_index);
        http_dbg(dbg);
        /* 打印缓冲区前 80 字节 */
        if (esp_resp_index > 0)
        {
            char dump[84];
            uint16_t dump_len = esp_resp_index > 80 ? 80 : esp_resp_index;
            memcpy(dump, esp_response_buf, dump_len);
            dump[dump_len] = '\0';
            /* 将不可打印字符替换为 '.' */
            for (uint16_t i = 0; i < dump_len; i++)
            {
                if (dump[i] < 0x20 && dump[i] != '\r' && dump[i] != '\n')
                    dump[i] = '.';
            }
            http_dbg(dump);
            http_dbg("\r\n");
        }
        return ESP_ERR_TIMEOUT;
    }

    /* 发送 HTTP 请求体 */
    ESP_ClearResponse();
    if (osMutexAcquire(espTxMutexHandle, 100) == osOK)
    {
        HAL_UART_Transmit(&huart2, (uint8_t *)http_req, strlen(http_req), 3000);
        osMutexRelease(espTxMutexHandle);
    }

    http_dbg("[HTTP] Waiting for SEND OK...\r\n");

    /* 等待 SEND OK */
    if (ESP_WaitAndMatch("SEND OK", ESP_TIMEOUT_MEDIUM) != ESP_OK)
    {
        http_dbg("[HTTP] SEND OK timeout\r\n");
        return ESP_ERR_AT_FAIL;
    }
    http_dbg("[HTTP] SEND OK\r\n");

    http_dbg("[HTTP] Waiting for +IPD...\r\n");

    /* 等待响应数据到达（+IPD 标记） */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < ESP_TIMEOUT_LONG)
    {
        if (osSemaphoreAcquire(espRespSemHandle, 200) == osOK)
        {
            if (ESP_FindInResponse("+IPD,"))
            {
                /* 给数据到达一点额外时间 */
                osDelay(500);
                http_dbg("[HTTP] Got +IPD\r\n");
                break;
            }
        }
    }

    if (!ESP_FindInResponse("+IPD,"))
    {
        http_dbg("[HTTP] +IPD timeout\r\n");
        return ESP_ERR_TIMEOUT;
    }

    /* 解析 HTTP 响应：
     * 1. 跳过 SEND OK 和 +IPD 前缀
     * 2. 找到 HTTP 头和 body 的分界 "\r\n\r\n"
     */
    {
        const char *ipd_start = strstr(esp_response_buf, "+IPD,");
        if (ipd_start)
        {
            /* 跳过 +IPD,<length>: 前缀 */
            body_start = strchr(ipd_start, ':');
            if (body_start)
            {
                body_start++;  /* 跳过冒号 */
            }
            else
            {
                body_start = ipd_start;
            }
        }
        else
        {
            body_start = esp_response_buf;
        }

        /* 找到 HTTP 头和 body 的分界 "\r\n\r\n" */
        const char *separator = strstr(body_start, "\r\n\r\n");
        if (separator)
        {
            body_start = separator + 4;  /* 跳过 "\r\n\r\n" */
        }
        else
        {
            http_dbg("[HTTP] No header/body separator found\r\n");
            return ESP_ERR_AT_FAIL;
        }
    }

    /* 计算 body 长度（到缓冲区末尾） */
    body_len = (uint16_t)(esp_resp_index - (body_start - esp_response_buf));
    if (body_len >= buf_size) body_len = buf_size - 1;

    memcpy(out_buf, body_start, body_len);
    out_buf[body_len] = '\0';
    if (out_len) *out_len = body_len;

    http_dbg("[HTTP] Response parsed OK\r\n");

    return ESP_OK;
}

uint8_t ESP_HTTP_GetTime(ESP_TimeInfo_t *time_info)
{
    if (time_info == NULL) return ESP_ERR_PARAM;

    /* 使用 ESP32 内置 SNTP 获取时间（最可靠的方式） */
    char sntp_buf[128];
    char *ptr;

    http_dbg("[TIME] Configuring SNTP...\r\n");

    /* 配置 SNTP：使能，时区 CST-8（东八区），NTP 服务器 */
    if (ESP_SendCmd("AT+CIPSNTPCFG=1,8,\"ntp.aliyun.com\",\"ntp1.aliyun.com\"",
                     "OK", ESP_TIMEOUT_SHORT) == ESP_OK)
    {
        http_dbg("[TIME] AT+CIPSNTPCFG OK\r\n");
    }
    else
    {
        /* 某些固件用 AT+SNTPCFG */
        http_dbg("[TIME] AT+CIPSNTPCFG failed, trying AT+SNTPCFG...\r\n");
        if (ESP_SendCmd("AT+SNTPCFG=1,8,\"ntp.aliyun.com\",\"ntp1.aliyun.com\"",
                         "OK", ESP_TIMEOUT_SHORT) == ESP_OK)
        {
            http_dbg("[TIME] AT+SNTPCFG OK\r\n");
        }
        else
        {
            http_dbg("[TIME] SNTP config failed!\r\n");
        }
    }

    /* 等待 SNTP 同步（需要更长时间，首次同步可能需要几秒到几十秒） */
    http_dbg("[TIME] Waiting 5s for SNTP sync...\r\n");
    osDelay(5000);

    /* 查询 SNTP 时间 */
    http_dbg("[TIME] Querying SNTP time...\r\n");
    ESP_ClearResponse();
    ESP_SendCmdInternal("AT+CIPSNTPTIME?");

    if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) != ESP_OK)
    {
        /* 备用命令 */
        ESP_ClearResponse();
        ESP_SendCmdInternal("AT+SNTPTIME?");

        if (ESP_WaitAndMatch("OK", ESP_TIMEOUT_SHORT) != ESP_OK)
        {
            http_dbg("[TIME] SNTP query failed\r\n");
            return ESP_ERR_AT_FAIL;
        }
    }

    /* 解析 SNTP 响应
     * 格式: +CIPSNTPTIME:Mon Jun 20 15:30:45 2026
     * 或:   +SNTPTIME:Mon Jun 20 15:30:45 2026
     */
    ptr = strstr(esp_response_buf, ":");
    if (!ptr)
    {
        http_dbg("[TIME] Parse error\r\n");
        return ESP_ERR_AT_FAIL;
    }
    ptr++;  /* 跳过冒号 */

    /* 跳过空格 */
    while (*ptr == ' ') ptr++;

    /* 保存原始时间字符串用于调试 */
    {
        char dbg[80];
        char *line_end = strchr(ptr, '\r');
        uint16_t tlen = line_end ? (uint16_t)(line_end - ptr) : strlen(ptr);
        if (tlen > 60) tlen = 60;
        memcpy(dbg, ptr, tlen);
        dbg[tlen] = '\0';
        sprintf(sntp_buf, "[TIME] SNTP: %s\r\n", dbg);
        http_dbg(sntp_buf);
    }

    /* 解析 "Mon Jun 20 15:30:45 2026" 格式 */
    {
        const char *months[] = {"Jan","Feb","Mar","Apr","May","Jun",
                                "Jul","Aug","Sep","Oct","Nov","Dec"};
        char weekday[4], month_str[4];
        int day, hour, minute, second, year;

        if (sscanf(ptr, "%3s %3s %d %d:%d:%d %d",
                   weekday, month_str, &day, &hour, &minute, &second, &year) >= 7)
        {
            time_info->year   = (uint16_t)year;
            time_info->day    = (uint8_t)day;
            time_info->hour   = (uint8_t)hour;
            time_info->minute = (uint8_t)minute;
            time_info->second = (uint8_t)second;

            /* 月份字符串转数字 */
            time_info->month = 0;
            for (uint8_t i = 0; i < 12; i++)
            {
                if (strncmp(month_str, months[i], 3) == 0)
                {
                    time_info->month = i + 1;
                    break;
                }
            }

            /* 计算星期几 (蔡勒公式) */
            {
                int y = time_info->year;
                int m = time_info->month;
                int d = time_info->day;

                if (m < 3) { m += 12; y--; }
                /* Zeller 公式: h=0=Sat,1=Sun,2=Mon,...,6=Fri */
                int h = (d + 13*(m+1)/5 + y + y/4 - y/100 + y/400) % 7;
                /* 转换为 1=Mon,...,7=Sun */
                time_info->weekday = (uint8_t)((h + 5) % 7 + 1);
            }

            http_dbg("[TIME] OK\r\n");
            return ESP_OK;
        }
    }

    http_dbg("[TIME] Parse format error\r\n");
    return ESP_ERR_AT_FAIL;
}

/**
 * @brief  解析 wttr.in 天气响应（竖线分隔格式）
 *         格式: 温度|天气描述|湿度|风速|气压|日出
 *         示例: "+25°C|Partly cloudy|65%|10 km/h|1013|05:30"
 * @param  response: 响应文本
 * @param  info:     天气信息输出
 */
static void ESP_ParseWeatherResponse(const char *response, ESP_WeatherInfo_t *info)
{
    char field_buf[64];
    const char *ptr = response;
    const char *field_start;
    uint8_t field = 0;
    uint16_t len;

    /* 跳过 +IPD 前缀（TCP 接收格式: +IPD,<length>:<data>） */
    if (strncmp(ptr, "+IPD,", 5) == 0)
    {
        ptr += 5;
        /* 跳过长度字段 */
        while (*ptr && *ptr != ':' && *ptr != '\r') ptr++;
        if (*ptr == ':') ptr++;
    }

    /* 跳过 +HTTPCLIENT: 前缀（如果存在） */
    if (strncmp(ptr, "+HTTPCLIENT:", 12) == 0)
    {
        ptr += 12;
        /* 跳过长度字段 */
        while (*ptr && *ptr != ':' && *ptr != '\r') ptr++;
        if (*ptr == ':') ptr++;
    }

    /* 跳过 HTTP 头（找到 \r\n\r\n 分界） */
    {
        const char *body_start = strstr(ptr, "\r\n\r\n");
        if (body_start)
        {
            ptr = body_start + 4;  /* 跳过 \r\n\r\n */
        }
    }

    while (*ptr && field < 6)
    {
        field_start = ptr;

        /* 找到 '|' 或行尾 */
        while (*ptr && *ptr != '|' && *ptr != '\r' && *ptr != '\n') ptr++;

        len = (uint16_t)(ptr - field_start);
        if (len > 0 && len < sizeof(field_buf))
        {
            memcpy(field_buf, field_start, len);
            field_buf[len] = '\0';

            /* 去除首尾空格 */
            char *s = field_buf;
            while (*s == ' ') s++;
            /* 去除尾部空格 */
            {
                int slen = strlen(s);
                while (slen > 0 && s[slen - 1] == ' ') s[--slen] = '\0';
            }

            switch (field)
            {
            case 0: /* 温度 "+25°C" 或 "25°C" */
                info->temperature = (int16_t)(atoi(s) * 10);
                break;
            case 1: /* 天气描述 "Partly cloudy" */
                strncpy(info->description, s, sizeof(info->description) - 1);
                info->description[sizeof(info->description) - 1] = '\0';
                break;
            case 2: /* 湿度 "65%" */
                info->humidity = (uint8_t)atoi(s);
                break;
            case 3: /* 风速 "10 km/h" 或 "→km/h"（包含特殊字符） */
                {
                    /* 跳过非数字字符（包括箭头符号） */
                    const char *num_start = s;
                    while (*num_start && !(*num_start >= '0' && *num_start <= '9') && *num_start != '-')
                    {
                        num_start++;
                    }
                    info->wind_speed = (int16_t)(atoi(num_start) * 10);
                }
                break;
            case 4: /* 气压 "1013" */
                info->pressure = (uint16_t)atoi(s);
                break;
            case 5: /* 日出时间 "05:30" */
                strncpy(info->sunrise, s, sizeof(info->sunrise) - 1);
                info->sunrise[sizeof(info->sunrise) - 1] = '\0';
                break;
            }
            field++;
        }

        /* 跳过分隔符 */
        if (*ptr == '|') ptr++;
        while (*ptr == '\r' || *ptr == '\n') ptr++;
    }
}

uint8_t ESP_HTTP_GetWeather(ESP_WeatherInfo_t *weather_info, const char *city)
{
    char body[512];
    uint16_t body_len;
    uint8_t ret;

    if (weather_info == NULL || city == NULL) return ESP_ERR_PARAM;

    memset(weather_info, 0, sizeof(ESP_WeatherInfo_t));

    /* 使用底层 TCP 连接方式获取天气（更可靠）
     * 步骤:
     * 1. 建立 TCP 连接到 wttr.in (端口 80)
     * 2. 发送 HTTP GET 请求
     * 3. 解析响应
     */
    {
        char path[64];
        char dbg[128];

        sprintf(dbg, "[WEATHER] Getting weather for: %s\r\n", city);
        http_dbg(dbg);

        /* 步骤 1: 建立 TCP 连接（带重试） */
        http_dbg("[WEATHER] Step 1: TCP connect to wttr.in:80...\r\n");
        for (uint8_t retry = 0; retry < 3; retry++)
        {
            if (retry > 0)
            {
                sprintf(dbg, "[WEATHER] TCP retry %d/3...\r\n", retry + 1);
                http_dbg(dbg);
                osDelay(2000);
            }

            ret = ESP_TCP_Connect("wttr.in", 80);
            if (ret == ESP_OK)
            {
                break;
            }
            sprintf(dbg, "[WEATHER] TCP connect attempt %d failed\r\n", retry + 1);
            http_dbg(dbg);
        }

        if (ret != ESP_OK)
        {
            http_dbg("[WEATHER] TCP connect failed after 3 attempts!\r\n");
            return ret;
        }

        /* 步骤 2: 发送 HTTP GET 请求
         * wttr.in format 字符串:
         * %t - 温度
         * %C - 天气描述
         * %h - 湿度
         * %w - 风速
         * %P - 气压（大写 P，小写 p 是降水量）
         * %S - 日出时间
         */
        sprintf(path, "/%s?format=%%t%%7C%%C%%7C%%h%%7C%%w%%7C%%P%%7C%%S", city);
        sprintf(dbg, "[WEATHER] Step 2: Sending HTTP GET %s\r\n", path);
        http_dbg(dbg);

        ret = ESP_HTTP_Get("wttr.in", path, body, sizeof(body), &body_len);

        /* 步骤 3: 关闭 TCP 连接 */
        http_dbg("[WEATHER] Step 3: Closing TCP connection...\r\n");
        ESP_TCP_Close();

        if (ret != ESP_OK)
        {
            http_dbg("[WEATHER] HTTP GET failed!\r\n");
            return ret;
        }

        sprintf(dbg, "[WEATHER] Got response, length=%d\r\n", body_len);
        http_dbg(dbg);

        /* 调试：打印 body 的前 100 个字符 */
        {
            char dump[120];
            uint16_t dump_len = body_len > 100 ? 100 : body_len;
            memcpy(dump, body, dump_len);
            dump[dump_len] = '\0';
            /* 将不可打印字符替换为 '.' */
            for (uint16_t i = 0; i < dump_len; i++)
            {
                if (dump[i] < 0x20 && dump[i] != '\r' && dump[i] != '\n')
                    dump[i] = '.';
            }
            sprintf(dbg, "[WEATHER] Body preview: %s\r\n", dump);
            http_dbg(dbg);
        }
    }

    /* 解析天气响应（竖线分隔格式） */
    ESP_ParseWeatherResponse(body, weather_info);

    /* 调试输出 */
    {
        char dbg[128];
        sprintf(dbg, "[WEATHER] %d.%d°C, %d%%, %dhPa\r\n",
                weather_info->temperature / 10, weather_info->temperature % 10,
                weather_info->humidity, weather_info->pressure);
        http_dbg(dbg);
    }

    http_dbg("[WEATHER] OK\r\n");
    return ESP_OK;
}

/* ======================== DeepSeek AI 问答实现 ======================== */

/**
 * @brief  建立 SSL 连接（用于 HTTPS）
 * @param  host: 主机名
 * @param  port: 端口号（通常 443）
 * @retval ESP_OK=成功
 */
static uint8_t ESP_TCP_SSL_Connect(const char *host, uint16_t port)
{
    char cmd[ESP_TX_BUF_SIZE];
    uint8_t ret;

    sprintf(cmd, "AT+CIPSTART=\"SSL\",\"%s\",%d", host, port);
    http_dbg("[SSL] Connecting...\r\n");

    ESP_ClearResponse();
    ESP_SendCmdInternal(cmd);
    ret = ESP_WaitMultiLine("CONNECT", ESP_TIMEOUT_SSL);

    if (ret == ESP_OK)
    {
        http_dbg("[SSL] Connected OK\r\n");
    }
    else
    {
        http_dbg("[SSL] Connect failed\r\n");
    }

    return ret;
}

/**
 * @brief  发送 HTTP POST 请求并获取响应体
 * @param  host:      主机名
 * @param  path:      URL 路径
 * @param  headers:   额外的 HTTP 头（如 Authorization）
 * @param  body:      请求体（JSON）
 * @param  out_buf:   响应体输出缓冲区
 * @param  buf_size:  缓冲区大小
 * @retval ESP_OK=成功
 */
static uint8_t ESP_HTTP_Post(const char *host, const char *path,
                              const char *headers, const char *body,
                              char *out_buf, uint16_t buf_size)
{
    char http_req[ESP_TX_BUF_SIZE];
    uint32_t start;
    uint16_t body_len = body ? strlen(body) : 0;

    /* 构造 HTTP POST 请求 */
    sprintf(http_req,
        "POST %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "%s"
        "\r\n"
        "%s",
        path, host, body_len,
        headers ? headers : "",
        body ? body : "");

    /* 发送数据长度 */
    char send_cmd[32];
    sprintf(send_cmd, "AT+CIPSEND=%d", (int)strlen(http_req));

    ESP_ClearResponse();
    ESP_SendCmdInternal(send_cmd);

    /* 等待 '>' 提示符 */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < 5000)
    {
        if (ESP_FindInResponse(">")) break;
        if (ESP_FindInResponse("ERROR") || ESP_FindInResponse("FAIL"))
        {
            return ESP_ERR_AT_FAIL;
        }
        osDelay(50);
    }

    if ((osKernelGetTickCount() - start) >= 5000)
    {
        http_dbg("[POST] CIPSEND timeout\r\n");
        return ESP_ERR_TIMEOUT;
    }

    /* 发送 HTTP 请求 */
    ESP_ClearResponse();
    if (osMutexAcquire(espTxMutexHandle, 100) == osOK)
    {
        HAL_UART_Transmit(&huart2, (uint8_t *)http_req, strlen(http_req), 5000);
        osMutexRelease(espTxMutexHandle);
    }

    /* 等待 SEND OK */
    if (ESP_WaitAndMatch("SEND OK", ESP_TIMEOUT_MEDIUM) != ESP_OK)
    {
        http_dbg("[POST] SEND OK timeout\r\n");
        return ESP_ERR_AT_FAIL;
    }

    /* 等待响应数据到达（+IPD 标记） */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < ESP_TIMEOUT_DEEPSEEK)
    {
        if (osSemaphoreAcquire(espRespSemHandle, 500) == osOK)
        {
            if (ESP_FindInResponse("+IPD,"))
            {
                /* 等待更多数据到达 */
                osDelay(2000);
                break;
            }
        }
    }

    if (!ESP_FindInResponse("+IPD,"))
    {
        http_dbg("[POST] +IPD timeout\r\n");
        return ESP_ERR_TIMEOUT;
    }

    /* 解析 HTTP 响应体 */
    {
        const char *ipd_start = strstr(esp_response_buf, "+IPD,");
        const char *body_start = NULL;

        if (ipd_start)
        {
            body_start = strchr(ipd_start, ':');
            if (body_start) body_start++;
        }
        else
        {
            body_start = esp_response_buf;
        }

        /* 跳过 HTTP 头 */
        const char *separator = strstr(body_start, "\r\n\r\n");
        if (separator)
        {
            body_start = separator + 4;
        }

        /* 计算并复制 body */
        uint16_t copy_len = (uint16_t)(esp_resp_index - (body_start - esp_response_buf));
        if (copy_len >= buf_size) copy_len = buf_size - 1;
        memcpy(out_buf, body_start, copy_len);
        out_buf[copy_len] = '\0';
    }

    return ESP_OK;
}

/**
 * @brief  从 JSON 中提取 "content" 字段值
 * @param  json: JSON 字符串
 * @param  out_buf: 输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval 1=成功, 0=失败
 */
static uint8_t DeepSeek_ParseContent(const char *json, char *out_buf, uint16_t buf_size)
{
    /* 查找 "content":" 模式 */
    const char *ptr = strstr(json, "\"content\":\"");
    if (!ptr)
    {
        /* 尝试带空格的格式 */
        ptr = strstr(json, "\"content\": \"");
        if (!ptr) return 0;
        ptr += 12;  /* 跳过 "content": " */
    }
    else
    {
        ptr += 11;  /* 跳过 "content":" */
    }

    /* 提取值（处理转义字符） */
    uint16_t i = 0;
    while (*ptr && i < buf_size - 1)
    {
        if (*ptr == '\\' && *(ptr + 1) == 'n')
        {
            /* 将 \n 转换为实际换行 */
            out_buf[i++] = '\r';
            out_buf[i++] = '\n';
            ptr += 2;
        }
        else if (*ptr == '\\' && *(ptr + 1) == '"')
        {
            /* 将 \" 转换为 " */
            out_buf[i++] = '"';
            ptr += 2;
        }
        else if (*ptr == '\\' && *(ptr + 1) == '\\')
        {
            /* 将 \\ 转换为 \ */
            out_buf[i++] = '\\';
            ptr += 2;
        }
        else if (*ptr == '"')
        {
            /* 结束引号 */
            break;
        }
        else
        {
            out_buf[i++] = *ptr++;
        }
    }
    out_buf[i] = '\0';
    return 1;
}

uint8_t ESP_DeepSeek_Init(void)
{
    http_dbg("[DS] DeepSeek init...\r\n");

    /* 连接 WiFi */
    http_dbg("[DS] Connecting WiFi...\r\n");
    if (ESP_WiFi_Connect(WIFI_SSID, WIFI_PASSWORD) != ESP_OK)
    {
        http_dbg("[DS] WiFi failed!\r\n");
        return ESP_ERR_WIFI_FAIL;
    }
    http_dbg("[DS] WiFi OK\r\n");

    /* 查询 IP */
    {
        char ip[16];
        if (ESP_WiFi_GetIP(ip) == ESP_OK)
        {
            char dbg[48];
            sprintf(dbg, "[DS] IP: %s\r\n", ip);
            http_dbg(dbg);
        }
    }

    return ESP_OK;
}

uint8_t ESP_DeepSeek_Ask(const char *question, char *answer_buf, uint16_t buf_size)
{
    static char deepseek_resp[DEEPSEEK_RESP_BUF_SIZE];

    if (question == NULL || answer_buf == NULL || buf_size == 0) return ESP_ERR_PARAM;

    answer_buf[0] = '\0';

    /* 构造 JSON 请求体 */
    char json_buf[ESP_TX_BUF_SIZE];

    /* 转义问题中的特殊字符（简化处理：只处理引号） */
    char escaped_q[256];
    {
        const char *src = question;
        char *dst = escaped_q;
        uint16_t i = 0;
        while (*src && i < sizeof(escaped_q) - 2)
        {
            if (*src == '"' || *src == '\\')
            {
                *dst++ = '\\';
                i++;
            }
            *dst++ = *src++;
            i++;
        }
        *dst = '\0';
    }

    sprintf(json_buf,
        "{\"model\":\"%s\",\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
        DEEPSEEK_MODEL, escaped_q);

    {
        char dbg[64];
        sprintf(dbg, "[DS] Asking: %s\r\n", question);
        http_dbg(dbg);
    }

    /* 建立 SSL 连接 */
    if (ESP_TCP_SSL_Connect(DEEPSEEK_HOST, DEEPSEEK_PORT) != ESP_OK)
    {
        http_dbg("[DS] SSL connect failed\r\n");
        return ESP_ERR_AT_FAIL;
    }

    /* 构造 Authorization 头 */
    char auth_header[256];
    sprintf(auth_header, "Authorization: Bearer %s\r\n", DEEPSEEK_API_KEY);

    /* 发送 POST 请求 */
    uint8_t ret = ESP_HTTP_Post(DEEPSEEK_HOST, DEEPSEEK_PATH,
                                 auth_header, json_buf,
                                 deepseek_resp, sizeof(deepseek_resp));

    /* 关闭连接 */
    ESP_SendCmd("AT+CIPCLOSE", "OK", ESP_TIMEOUT_SHORT);

    if (ret != ESP_OK)
    {
        http_dbg("[DS] HTTP POST failed\r\n");
        return ret;
    }

    /* 解析响应 */
    if (DeepSeek_ParseContent(deepseek_resp, answer_buf, buf_size))
    {
        char dbg[64];
        sprintf(dbg, "[DS] Answer len=%d\r\n", (int)strlen(answer_buf));
        http_dbg(dbg);
        return ESP_OK;
    }
    else
    {
        /* 解析失败，返回原始响应的前一部分 */
        uint16_t copy_len = strlen(deepseek_resp);
        if (copy_len >= buf_size) copy_len = buf_size - 1;
        memcpy(answer_buf, deepseek_resp, copy_len);
        answer_buf[copy_len] = '\0';
        http_dbg("[DS] Parse failed, raw response returned\r\n");
        return ESP_OK;
    }
}

/**
 * @brief  语音问答桥接函数: 向DeepSeek提问并获取TTS友好的回答
 * @param  question: 问题文本 (来自ASRPRO语音识别)
 * @param  answer_buf: 回答输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval ESP_OK=成功, 其他=失败
 * @note   此函数会自动处理:
 *         1. 调用DeepSeek API获取回答
 *         2. 清理回答中的Markdown格式符号 (使TTS播报更自然)
 *         3. 截断过长的回答 (适配ASRPRO TTS限制)
 */
uint8_t ESP_ASRPRO_AskDeepSeek(const char *question, char *answer_buf, uint16_t buf_size)
{
    if (question == NULL || answer_buf == NULL || buf_size == 0) return ESP_ERR_PARAM;

    /* 调用 DeepSeek API */
    uint8_t ret = ESP_DeepSeek_Ask(question, answer_buf, buf_size);
    if (ret != ESP_OK)
    {
        return ret;
    }

    /* 清理回答中的Markdown格式符号, 使TTS播报更自然 */
    {
        char *src = answer_buf;
        char *dst = answer_buf;
        uint16_t len = 0;

        while (*src && len < buf_size - 1)
        {
            /* 跳过 Markdown 标记: **, ##, -, `, ~ */
            if ((*src == '*' && *(src + 1) == '*') ||
                (*src == '#' && (*(src + 1) == '#' || *(src + 1) == ' ')) ||
                (*src == '`'))
            {
                src++;
                continue;
            }
            /* 跳过单独的 * 和 ~ */
            if (*src == '*' || *src == '~')
            {
                src++;
                continue;
            }
            /* 保留换行符 (用于TTS分段) */
            if (*src == '\r')
            {
                src++;
                continue;
            }
            /* 将多个连续空格压缩为一个 */
            if (*src == ' ' && *(src + 1) == ' ')
            {
                src++;
                continue;
            }

            *dst++ = *src++;
            len++;
        }
        *dst = '\0';
    }

    /* 去除首尾空白 */
    {
        char *p = answer_buf;
        while (*p == ' ' || *p == '\n' || *p == '\r') p++;
        if (p != answer_buf)
        {
            memmove(answer_buf, p, strlen(p) + 1);
        }
        int slen = strlen(answer_buf);
        while (slen > 0 && (answer_buf[slen - 1] == ' ' ||
                            answer_buf[slen - 1] == '\n' ||
                            answer_buf[slen - 1] == '\r'))
        {
            answer_buf[--slen] = '\0';
        }
    }

    return ESP_OK;
}

/* ======================== 数据存储 API 实现 ======================== */

ESP_DataStore_t* ESP_GetDataStore(void)
{
    return &esp_data_store;
}

void ESP_StoreTime(const ESP_TimeInfo_t *time)
{
    if (time != NULL)
    {
        esp_data_store.time = *time;
        esp_data_store.time_valid = 1;
        esp_data_store.last_time_update = osKernelGetTickCount();
    }
}

void ESP_StoreWeather(const ESP_WeatherInfo_t *weather)
{
    if (weather != NULL)
    {
        esp_data_store.weather = *weather;
        esp_data_store.weather_valid = 1;
        esp_data_store.last_weather_update = osKernelGetTickCount();
    }
}

void ESP_StoreWiFiInfo(const char *ip, const char *ssid, int8_t rssi)
{
    if (ip != NULL)
    {
        strncpy(esp_data_store.ip, ip, sizeof(esp_data_store.ip) - 1);
        esp_data_store.ip[sizeof(esp_data_store.ip) - 1] = '\0';
    }
    if (ssid != NULL)
    {
        strncpy(esp_data_store.ssid, ssid, sizeof(esp_data_store.ssid) - 1);
        esp_data_store.ssid[sizeof(esp_data_store.ssid) - 1] = '\0';
    }
    esp_data_store.rssi = rssi;
}

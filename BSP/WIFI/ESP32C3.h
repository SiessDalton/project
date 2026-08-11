#ifndef __ESP32C3_H
#define __ESP32C3_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* ======================== 缓冲区与超时配置 ======================== */
#define ESP_RX_BUF_SIZE       1024    /* 完整响应缓冲区 */
#define ESP_TX_BUF_SIZE       512     /* 发送命令缓冲区 */
#define ESP_LINE_BUF_SIZE     256     /* 单行缓冲区 */
#define ESP_RX_QUEUE_SIZE     256     /* UART RX 字节队列深度 */

#define ESP_TIMEOUT_SHORT     2000    /* 短超时 (AT, 查询类) */
#define ESP_TIMEOUT_MEDIUM    5000    /* 中超时 (扫描, 连接) */
#define ESP_TIMEOUT_LONG      20000   /* 长超时 (WiFi 连接) */
#define ESP_TIMEOUT_SSL       30000   /* SSL 连接超时 */
#define ESP_TIMEOUT_DEEPSEEK  60000   /* DeepSeek API 超时（AI 生成需要较长时间） */

/* ======================== DeepSeek API 配置 ======================== */
#define DEEPSEEK_HOST         "api.deepseek.com"
#define DEEPSEEK_PORT         443
#define DEEPSEEK_PATH         "/chat/completions"
#define DEEPSEEK_MODEL        "deepseek-reasoner"
#define DEEPSEEK_RESP_BUF_SIZE  4096  /* DeepSeek 响应缓冲区 */

/* ======================== 用户配置 ======================== */
#define WIFI_SSID             "WIFI_ESP"
#define WIFI_PASSWORD         "88888888"
#define DEEPSEEK_API_KEY      "sk-795c363aa66646f4a676d85cf0e65d67"

/* ======================== WiFi 模式定义 ======================== */
#define ESP_WIFI_MODE_STA     1       /* Station 模式 */
#define ESP_WIFI_MODE_AP      2       /* SoftAP 模式 */
#define ESP_WIFI_MODE_STAAP   3       /* Station + SoftAP 模式 */

/* ======================== 返回值定义 ======================== */
#define ESP_OK                0
#define ESP_ERR_TIMEOUT       1
#define ESP_ERR_AT_FAIL       2
#define ESP_ERR_WIFI_FAIL     3
#define ESP_ERR_PARAM         4

/* ======================== WiFi 信息结构体 ======================== */
typedef struct {
    char ip[16];            /* IP 地址 */
    char mac[18];           /* MAC 地址 */
    char gateway[16];       /* 网关 */
    char netmask[16];       /* 子网掩码 */
    char ssid[64];          /* 已连接的 AP 名称 */
    int8_t rssi;            /* 信号强度 */
} ESP_WiFiInfo_t;

/* ======================== AP 扫描结果结构体 ======================== */
typedef struct {
    char ssid[64];
    int8_t rssi;
    char mac[18];
    uint8_t channel;
    uint8_t enc_type;       /* 加密类型 */
} ESP_APInfo_t;

#define ESP_AP_SCAN_MAX       15      /* 最大扫描 AP 数量 */

/* ======================== HTTP 时间信息结构体 ======================== */
typedef struct {
    uint16_t year;
    uint8_t  month;         /* 1-12 */
    uint8_t  day;           /* 1-31 */
    uint8_t  hour;          /* 0-23 */
    uint8_t  minute;        /* 0-59 */
    uint8_t  second;        /* 0-59 */
    uint8_t  weekday;       /* 1=周一, 7=周日 */
} ESP_TimeInfo_t;

/* ======================== HTTP 天气信息结构体 ======================== */
typedef struct {
    int16_t  temperature;   /* 温度 (°C * 10, 如 256 = 25.6°C) */
    int16_t  feels_like;    /* 体感温度 (°C * 10) */
    uint8_t  humidity;      /* 湿度 (%) */
    int16_t  wind_speed;    /* 风速 (km/h * 10) */
    uint16_t pressure;      /* 气压 (hPa) */
    char     description[32]; /* 天气描述 (如 "晴", "多云") */
    char     sunrise[8];    /* 日出时间 (如 "05:30") */
} ESP_WeatherInfo_t;

/* ======================== 数据存储结构体 ======================== */
typedef struct {
    /* 时间信息 */
    ESP_TimeInfo_t time;
    uint8_t        time_valid;       /* 时间是否有效 */

    /* 天气信息 */
    ESP_WeatherInfo_t weather;
    uint8_t           weather_valid;  /* 天气是否有效 */

    /* WiFi 信息 */
    char     ip[16];                  /* IP 地址 */
    char     ssid[64];                /* 已连接的 SSID */
    int8_t   rssi;                    /* 信号强度 */

    /* 更新时间戳 */
    uint32_t last_time_update;        /* 上次时间更新的 tick */
    uint32_t last_weather_update;     /* 上次天气更新的 tick */
} ESP_DataStore_t;

/* ======================== FreeRTOS 对象句柄 (在 freertos.c 中创建) ======================== */
#include "cmsis_os2.h"

extern osMessageQueueId_t espRxQueueHandle;   /* UART RX 字节队列 */
extern osMutexId_t        espTxMutexHandle;   /* TX 互斥锁 */
extern uint8_t            esp_rx_byte;        /* UART 中断单字节接收缓存 */

/* ======================== 初始化与基础指令 ======================== */

/**
 * @brief  初始化 ESP32C3 驱动（开启 UART 中断接收）
 * @note   必须在 FreeRTOS 调度器启动后、使用其他 ESP 函数前调用
 */
void ESP_Init(void);

/**
 * @brief  ESP32C3 UART 接收处理任务（FreeRTOS 线程）
 *         从队列中取字节，按行组装响应，通知等待的任务
 */
void ESP_RxTask(void *argument);

/**
 * @brief  清空响应缓冲区
 */
void ESP_ClearResponse(void);

/**
 * @brief  发送 AT 命令并返回结果（通用查询）
 * @param  cmd: AT 命令字符串
 * @retval ESP_OK=成功, 其他=失败
 * @note   发送后可通过 ESP_GetResponse() 获取完整响应
 */
uint8_t ESP_SendQuery(const char *cmd);

/**
 * @brief  发送 AT 指令并等待期望的响应
 * @param  cmd:       AT 指令字符串（不含 \r\n）
 * @param  expected:  期望的响应关键字（如 "OK", "WIFI GOT IP"）
 * @param  timeout_ms: 超时时间（毫秒）
 * @retval ESP_OK=成功, ESP_ERR_TIMEOUT=超时, ESP_ERR_AT_FAIL=返回ERROR
 */
uint8_t ESP_SendCmd(const char *cmd, const char *expected, uint32_t timeout_ms);

/**
 * @brief  仅发送 AT 指令，不等待响应
 */
void ESP_SendRaw(const char *cmd);

/**
 * @brief  获取最后一次完整的响应内容
 * @retval 响应字符串指针（有效期到下次接收）
 */
const char *ESP_GetResponse(void);

/**
 * @brief  测试 AT 通信
 * @retval ESP_OK=成功
 */
uint8_t ESP_TestAT(void);

/**
 * @brief  重启 ESP32C3 (AT+RST)
 * @retval ESP_OK=成功
 */
uint8_t ESP_Reset(void);

/**
 * @brief  恢复出厂设置 (AT+RESTORE)
 * @retval ESP_OK=成功
 */
uint8_t ESP_Restore(void);

/**
 * @brief  查询固件版本 (AT+GMR)
 * @param  buf: 输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval ESP_OK=成功
 */
uint8_t ESP_GetVersion(char *buf, uint16_t buf_size);

/**
 * @brief  关闭回显 (ATE0)
 */
void ESP_EchoOff(void);

/* ======================== WiFi 功能 ======================== */

/**
 * @brief  设置 WiFi 模式 (AT+CWMODE)
 * @param  mode: ESP_WIFI_MODE_STA / ESP_WIFI_MODE_AP / ESP_WIFI_MODE_STAAP
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_SetMode(uint8_t mode);

/**
 * @brief  连接 WiFi 热点 (AT+CWJAP)
 * @param  ssid: 热点名称
 * @param  password: 密码
 * @retval ESP_OK=成功, ESP_ERR_WIFI_FAIL=失败
 */
uint8_t ESP_WiFi_Connect(const char *ssid, const char *password);

/**
 * @brief  断开 WiFi (AT+CWQAP)
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_Disconnect(void);

/**
 * @brief  扫描可用 AP (AT+CWLAP)
 * @param  results: AP 信息数组
 * @param  max_count: 数组最大容量
 * @param  actual_count: 实际扫描到的 AP 数量
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_ScanAP(ESP_APInfo_t *results, uint8_t max_count, uint8_t *actual_count);

/**
 * @brief  获取本机 IP 地址 (AT+CIFSR)
 * @param  ip_buf: IP 地址输出缓冲区（至少 16 字节）
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_GetIP(char *ip_buf);

/**
 * @brief  获取 Station MAC 地址 (AT+CIPSTAMAC)
 * @param  mac_buf: MAC 地址输出缓冲区（至少 18 字节）
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_GetMAC(char *mac_buf);

/**
 * @brief  设置上电自动连接 (AT+CWAUTOCONN)
 * @param  enable: 1=使能, 0=禁用
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_SetAutoConn(uint8_t enable);

/**
 * @brief  查询 WiFi 连接状态 (AT+CWSTATE)
 * @param  state: 返回状态值 (0=未连接, 2=已连接等)
 * @param  ssid:  已连接 AP 名称输出（可为 NULL）
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_GetState(uint8_t *state, char *ssid);

/**
 * @brief  设置 Station IP 地址 (AT+CIPSTA)
 * @param  ip: IP 地址字符串
 * @param  gateway: 网关（可为 NULL）
 * @param  netmask: 子网掩码（可为 NULL）
 * @retval ESP_OK=成功
 */
uint8_t ESP_WiFi_SetIP(const char *ip, const char *gateway, const char *netmask);

/* ======================== 通用工具 ======================== */

/**
 * @brief  设置 UART 波特率 (AT+UART_CUR)
 * @param  baudrate: 波特率
 * @retval ESP_OK=成功
 */
uint8_t ESP_SetBaudrate(uint32_t baudrate);

/**
 * @brief  查询剩余堆空间 (AT+SYSRAM)
 * @param  free_bytes: 返回空闲字节数
 * @retval ESP_OK=成功
 */
uint8_t ESP_GetSysRAM(uint32_t *free_bytes);

/* ======================== HTTP 网络功能 ======================== */

/**
 * @brief  注册 HTTP 调试输出回调函数
 * @param  cb: 调试输出函数指针（如 Debug_Print），传 NULL 关闭调试
 */
void ESP_HTTP_SetDebugCallback(void (*cb)(const char *msg));

/**
 * @brief  通过 HTTP 请求获取网络时间
 * @param  time_info: 时间信息输出结构体（秒分时日月年星期）
 * @retval ESP_OK=成功, ESP_ERR_TIMEOUT=超时, ESP_ERR_AT_FAIL=请求失败
 * @note   使用 worldtimeapi.org API，需先连接 WiFi
 */
uint8_t ESP_HTTP_GetTime(ESP_TimeInfo_t *time_info);

/**
 * @brief  通过 HTTP 请求获取天气信息
 * @param  weather_info: 天气信息输出结构体
 * @param  city: 城市名称（拼音，如 "beijing", "shanghai"）
 * @retval ESP_OK=成功, ESP_ERR_TIMEOUT=超时, ESP_ERR_AT_FAIL=请求失败
 * @note   使用 wttr.in API，需先连接 WiFi
 */
uint8_t ESP_HTTP_GetWeather(ESP_WeatherInfo_t *weather_info, const char *city);

/* ======================== 数据存储 API ======================== */

/**
 * @brief  获取数据存储结构体指针
 * @retval ESP_DataStore_t 指针
 */
ESP_DataStore_t* ESP_GetDataStore(void);

/**
 * @brief  更新存储的时间信息
 * @param  time: 时间信息
 */
void ESP_StoreTime(const ESP_TimeInfo_t *time);

/**
 * @brief  更新存储的天气信息
 * @param  weather: 天气信息
 */
void ESP_StoreWeather(const ESP_WeatherInfo_t *weather);

/**
 * @brief  更新存储的 WiFi 信息
 * @param  ip: IP 地址
 * @param  ssid: SSID
 * @param  rssi: 信号强度
 */
void ESP_StoreWiFiInfo(const char *ip, const char *ssid, int8_t rssi);

/* ======================== DeepSeek AI 问答 ======================== */

/**
 * @brief  初始化 DeepSeek（连接 WiFi）
 * @retval ESP_OK=成功
 */
uint8_t ESP_DeepSeek_Init(void);

/**
 * @brief  向 DeepSeek 发送问题并获取回答
 * @param  question: 问题字符串
 * @param  answer_buf: 回答输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval ESP_OK=成功
 */
uint8_t ESP_DeepSeek_Ask(const char *question, char *answer_buf, uint16_t buf_size);

/**
 * @brief  语音问答桥接函数: 向DeepSeek提问并获取TTS友好的回答
 * @param  question: 问题文本 (来自ASRPRO语音识别)
 * @param  answer_buf: 回答输出缓冲区
 * @param  buf_size: 缓冲区大小
 * @retval ESP_OK=成功, 其他=失败
 * @note   自动清理Markdown格式, 适配ASRPRO TTS播报
 */
uint8_t ESP_ASRPRO_AskDeepSeek(const char *question, char *answer_buf, uint16_t buf_size);

#ifdef __cplusplus
}
#endif

#endif /* __ESP32C3_H */

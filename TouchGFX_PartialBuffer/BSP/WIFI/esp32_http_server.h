/**
 ******************************************************************************
 * @file    esp32_http_server.h
 * @brief   ESP32C3 HTTP Server - 微信小程序后端 API
 * @note    基于 ESP32 AT 指令实现的简易 HTTP Server
 *          提供 RESTful API 供微信小程序远程监控和控制
 ******************************************************************************
 */

#ifndef __ESP32_HTTP_SERVER_H
#define __ESP32_HTTP_SERVER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "ESP32C3.h"
#include <stdint.h>

/* ======================== HTTP Server 配置 ======================== */

#define HTTP_SERVER_PORT          80
#define HTTP_MAX_REQ_SIZE         512       /* 最大请求大小 */
#define HTTP_MAX_RESP_SIZE        2048      /* 最大响应大小 */
#define HTTP_MAX_PATH_LEN         64        /* URL 路径最大长度 */
#define HTTP_CONNECTION_TIMEOUT   30000     /* 连接超时 (ms) */

/* ======================== HTTP 状态码 ======================== */

#define HTTP_STATUS_OK            200
#define HTTP_STATUS_BAD_REQUEST   400
#define HTTP_STATUS_NOT_FOUND     404
#define HTTP_STATUS_SERVER_ERROR  500

/* ======================== HTTP 方法 ======================== */

typedef enum {
    HTTP_METHOD_GET = 0,
    HTTP_METHOD_POST,
    HTTP_METHOD_UNKNOWN
} HttpMethod_t;

/* ======================== HTTP 请求结构体 ======================== */

typedef struct {
    HttpMethod_t method;
    char         path[HTTP_MAX_PATH_LEN];
    char         body[HTTP_MAX_REQ_SIZE];
    uint16_t     body_len;
} HttpRequest_t;

/* ======================== HTTP 响应结构体 ======================== */

typedef struct {
    uint16_t    status_code;
    const char* content_type;
    char        body[HTTP_MAX_RESP_SIZE];
    uint16_t    body_len;
} HttpResponse_t;

/* ======================== API 端点处理函数类型 ======================== */

typedef void (*HttpHandler_t)(HttpRequest_t* req, HttpResponse_t* resp);

/* ======================== API 数据结构 ======================== */

/**
 * @brief 传感器综合数据 (GET /api/sensors)
 */
typedef struct {
    /* AHT20 温湿度 */
    float    temperature;        /* 温度 (°C) */
    float    humidity;           /* 湿度 (%) */
    uint8_t  temp_valid;         /* 温度数据有效 */

    /* BH1750 光照 */
    double   lux;                /* 照度 (lx) */
    uint8_t  lux_valid;          /* 光照数据有效 */

    /* LD2410 雷达 */
    uint8_t  person_present;     /* 是否有人 */
    uint16_t moving_distance;    /* 运动目标距离 (cm) */
    uint16_t stationary_distance;/* 静止目标距离 (cm) */
    uint8_t  motion_state;       /* 运动状态 */

    /* AI 推理 */
    float    ai_person_prob;     /* AI 人员检测概率 (0.0~1.0) */
    uint8_t  ai_threshold;       /* AI 检测阈值 (百分比) */

    /* MQ-4 燃气 */
    uint16_t mq4_adc;            /* MQ-4 ADC 原始值 */
    float    mq4_voltage;        /* MQ-4 电压 (V) */

    /* 系统 */
    uint32_t uptime;             /* 系统运行时间 (s) */
    uint8_t  low_power_mode;     /* 低功耗模式 */
} SensorData_t;

/**
 * @brief 健康监测数据 (GET /api/health)
 */
typedef struct {
    uint8_t  person_present;     /* 人员存在 */
    float    person_prob;        /* 人员概率 */
    uint8_t  posture_on;         /* 坐姿监测开关 */
    uint8_t  posture_warning;    /* 坐姿警告 */
    uint8_t  fatigue_on;         /* 疲劳检测开关 */
    uint8_t  fatigue_warning;    /* 疲劳警告 */
    uint8_t  low_power_active;   /* 低功耗模式 */
    uint32_t presence_duration;  /* 持续有人时间 (s) */
} HealthData_t;

/**
 * @brief 设备状态数据 (GET /api/status)
 */
typedef struct {
    /* 传感器概览 */
    float    temperature;
    float    humidity;
    double   lux;
    uint8_t  person_present;
    float    person_prob;

    /* 时间 */
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  weekday;

    /* 天气 */
    int16_t  weather_temp;       /* 室外温度 (°C * 10) */
    uint8_t  weather_humidity;   /* 室外湿度 (%) */
    char     weather_desc[32];   /* 天气描述 */
    char     location[32];       /* 位置 */

    /* 设备 */
    char     device_ip[16];      /* 设备 IP */
    char     wifi_ssid[64];      /* WiFi SSID */
    int8_t   wifi_rssi;          /* WiFi 信号强度 */
    uint32_t uptime;
    uint8_t  low_power_mode;
} DeviceStatus_t;

/**
 * @brief 设备配置数据 (GET /api/config)
 */
typedef struct {
    /* 显示 */
    uint16_t lcd_width;          /* 480 */
    uint16_t lcd_height;         /* 320 */
    uint8_t  lcd_bpp;            /* 16 */

    /* QSPI */
    uint32_t flash_size;         /* 8MB */
    uint32_t flash_id;           /* 0xEF4018 */

    /* AI */
    float    ai_threshold;       /* 0.6 */
    uint8_t  person_wake_count;  /* 5 */

    /* FreeRTOS */
    uint32_t tick_rate;          /* 1000 */
    uint32_t heap_size;          /* 81920 */
    uint8_t  max_priorities;     /* 56 */

    /* 传感器地址 */
    uint8_t  aht20_addr;         /* 0x38 */
    uint8_t  bh1750_addr;        /* 0x46 */

    /* WiFi */
    char     wifi_ssid[64];
    char     wifi_password[64];

    /* 固件 */
    char     fw_version[16];
    char     touchgfx_version[16];
} DeviceConfig_t;

/**
 * @brief 控制命令 (POST /api/control)
 */
typedef enum {
    CTRL_CMD_NONE = 0,
    CTRL_CMD_HOME,              /* 返回主页 */
    CTRL_CMD_STUDY,             /* 专注模式 */
    CTRL_CMD_SLEEP,             /* 助眠模式 */
    CTRL_CMD_TIMER,             /* 定时器 */
    CTRL_CMD_MORE,              /* 更多 */
    CTRL_CMD_TEMP,              /* 温度页面 */
    CTRL_CMD_BRON,              /* 自动亮度开 */
    CTRL_CMD_BROF,              /* 自动亮度关 */
    CTRL_CMD_HLTH,              /* 健康检测 */
    CTRL_CMD_PTON,              /* 坐姿开 */
    CTRL_CMD_PTOF,              /* 坐姿关 */
    CTRL_CMD_FTON,              /* 疲劳开 */
    CTRL_CMD_FTOF,              /* 疲劳关 */
    CTRL_CMD_BUZZER,            /* 蜂鸣器 */
    CTRL_CMD_LED_RGB,           /* RGB LED */
    CTRL_CMD_REBOOT,            /* 重启设备 */
} ControlCmd_t;

/* ======================== HTTP Server API ======================== */

/**
 * @brief  初始化 HTTP Server
 * @note   启动 ESP32 AT+CIPSERVER, 监听端口 80
 * @retval ESP_OK=成功
 */
uint8_t HTTP_Server_Init(void);

/**
 * @brief  HTTP Server 处理任务
 * @note   在 FreeRTOS 任务中周期调用, 处理传入的 HTTP 请求
 * @param  argument: 未使用
 */
void HTTP_Server_Task(void *argument);

/**
 * @brief  处理接收到的 HTTP 请求
 * @param  request_data: AT 命令返回的请求数据字符串
 * @retval 响应字符串 (必须在调用后立即发送, 不可长期持有)
 */
char* HTTP_Server_HandleRequest(const char *request_data);

/**
 * @brief  构建 JSON 传感器数据
 * @param  buf: 输出缓冲区
 * @param  size: 缓冲区大小
 * @retval 实际写入的字节数
 */
uint16_t HTTP_BuildSensorJson(char *buf, uint16_t size);

/**
 * @brief  构建 JSON 健康数据
 * @param  buf: 输出缓冲区
 * @param  size: 缓冲区大小
 * @retval 实际写入的字节数
 */
uint16_t HTTP_BuildHealthJson(char *buf, uint16_t size);

/**
 * @brief  构建 JSON 设备状态
 * @param  buf: 输出缓冲区
 * @param  size: 缓冲区大小
 * @retval 实际写入的字节数
 */
uint16_t HTTP_BuildStatusJson(char *buf, uint16_t size);

/**
 * @brief  构建 JSON 设备配置
 * @param  buf: 输出缓冲区
 * @param  size: 缓冲区大小
 * @retval 实际写入的字节数
 */
uint16_t HTTP_BuildConfigJson(char *buf, uint16_t size);

/**
 * @brief  执行控制命令
 * @param  cmd: 控制命令字符串
 * @retval 0=成功, 其他=失败
 */
uint8_t HTTP_ExecControlCmd(const char *cmd);

/**
 * @brief  设置 HTTP Server 参数（供微信小程序远程配置）
 * @param  key: 参数名
 * @param  value: 参数值
 * @retval 0=成功, 其他=失败
 */
uint8_t HTTP_SetParameter(const char *key, const char *value);

#ifdef __cplusplus
}
#endif

#endif /* __ESP32_HTTP_SERVER_H */

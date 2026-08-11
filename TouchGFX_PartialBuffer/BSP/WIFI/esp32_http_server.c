/**
 ******************************************************************************
 * @file    esp32_http_server.c
 * @brief   ESP32C3 HTTP Server 实现 - 微信小程序后端 API
 * @note    基于 ESP32 AT 指令的简易 HTTP 服务器
 *          处理来自微信小程序的 RESTful API 请求
 ******************************************************************************
 */

#include "esp32_http_server.h"
#include "./BSP/AHT20/AHT20.h"
#include "./BSP/BH1750/BH1750.h"
#include "./BSP/LD2410/ld2410.h"
#include "./BSP/ASRPRO/ASRPRO.h"
#include "./BSP/OpenMV/openmv.h"
#include "./BSP/USART/USART_Test.h"
#include "app_x-cube-ai.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ======================== 外部变量声明 ======================== */

extern volatile float    aht20_temperature;      /* AHT20.h:30 */
extern volatile float    aht20_humidity;         /* AHT20.h:31 */
extern volatile uint8_t  bh1750_auto_enabled;    /* BH1750.h:43 */
extern volatile uint8_t  g_low_power_active;     /* freertos.c:57 */
extern float             ai_person_prob;         /* app_x-cube-ai.h:32 */

/* SuperVisorTask 中的状态变量 (需要导出) */
extern uint8_t openmv_fatigue_on;    /* 疲劳检测状态 */
extern uint8_t openmv_posture_on;    /* 坐姿检测状态 */

/* ======================== 静态变量 ======================== */

static char g_resp_body[HTTP_MAX_RESP_SIZE];  /* 响应内容缓冲区 */
static char g_resp_full[HTTP_MAX_RESP_SIZE + 512]; /* 完整 HTTP 响应 */
static uint32_t g_server_start_tick;          /* 服务器启动 tick */

/* ======================== JSON 构建辅助宏 ======================== */

#define JSON_ADD_KEY_STRING(buf, pos, key, val) \
    pos += snprintf(buf + pos, HTTP_MAX_RESP_SIZE - pos, "\"%s\":\"%s\",", key, val)

#define JSON_ADD_KEY_FLOAT(buf, pos, key, val) \
    pos += snprintf(buf + pos, HTTP_MAX_RESP_SIZE - pos, "\"%s\":%.1f,", key, val)

#define JSON_ADD_KEY_INT(buf, pos, key, val) \
    pos += snprintf(buf + pos, HTTP_MAX_RESP_SIZE - pos, "\"%s\":%d,", key, val)

#define JSON_ADD_KEY_DOUBLE(buf, pos, key, val) \
    pos += snprintf(buf + pos, HTTP_MAX_RESP_SIZE - pos, "\"%s\":%.2f,", key, val)

#define JSON_ADD_KEY_UINT(buf, pos, key, val) \
    pos += snprintf(buf + pos, HTTP_MAX_RESP_SIZE - pos, "\"%s\":%u,", key, val)

/* 移除末尾多余的逗号 */
#define JSON_FIX_TRAILING_COMMA(buf, pos) \
    if (pos > 1 && buf[pos - 1] == ',') { buf[pos - 1] = '\0'; pos--; }

/* ======================== HTTP 响应构建 ======================== */

/**
 * @brief  构建 HTTP 200 JSON 响应
 */
static char* BuildJsonResponse(uint16_t json_len)
{
    memset(g_resp_full, 0, sizeof(g_resp_full));
    snprintf(g_resp_full, sizeof(g_resp_full),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "\r\n"
        "%s",
        json_len, g_resp_body);
    return g_resp_full;
}

/**
 * @brief  构建 HTTP 错误响应
 */
static char* BuildErrorResponse(uint16_t status_code, const char *msg)
{
    memset(g_resp_body, 0, sizeof(g_resp_body));
    int json_len = snprintf(g_resp_body, sizeof(g_resp_body),
        "{\"error\":true,\"code\":%d,\"message\":\"%s\"}",
        status_code, msg);

    memset(g_resp_full, 0, sizeof(g_resp_full));
    snprintf(g_resp_full, sizeof(g_resp_full),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        status_code,
        status_code == 400 ? "Bad Request" :
        status_code == 404 ? "Not Found" : "Internal Server Error",
        json_len, g_resp_body);
    return g_resp_full;
}

/**
 * @brief  构建 CORS 预检响应 (OPTIONS)
 */
static char* BuildCorsResponse(void)
{
    memset(g_resp_full, 0, sizeof(g_resp_full));
    snprintf(g_resp_full, sizeof(g_resp_full),
        "HTTP/1.1 204 No Content\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Content-Length: 0\r\n"
        "\r\n");
    return g_resp_full;
}

/* ======================== JSON 数据构建函数 ======================== */

uint16_t HTTP_BuildSensorJson(char *buf, uint16_t size)
{
    LD2410_Data_t *radar = LD2410_GetData();
    int pos = 0;
    pos += snprintf(buf + pos, size - pos, "{");

    /* AHT20 温湿度 */
    pos += snprintf(buf + pos, size - pos,
        "\"aht20\":{"
        "\"temperature\":%.1f,"
        "\"humidity\":%.1f,"
        "\"valid\":%d"
        "},",
        aht20_temperature, aht20_humidity,
        (aht20_temperature > -50.0f) ? 1 : 0);

    /* BH1750 光照 */
    double lux = BH1750_ReadLux();
    pos += snprintf(buf + pos, size - pos,
        "\"bh1750\":{"
        "\"lux\":%.1f,"
        "\"valid\":%d,"
        "\"auto_enabled\":%d"
        "},",
        lux, (lux >= 0) ? 1 : 0, bh1750_auto_enabled);

    /* LD2410 雷达 */
    pos += snprintf(buf + pos, size - pos,
        "\"ld2410\":{"
        "\"person_present\":%d,"
        "\"moving_distance\":%d,"
        "\"moving_energy\":%d,"
        "\"stationary_distance\":%d,"
        "\"stationary_energy\":%d,"
        "\"motion_state\":%d,"
        "\"frame_count\":%d"
        "},",
        radar->moving_target.target_exist,
        radar->moving_target.distance,
        radar->moving_target.energy,
        radar->stationary_target.distance,
        radar->stationary_target.energy,
        radar->motion_state,
        radar->frame_count);

    /* AI 推理 */
    extern float ai_person_prob;
    pos += snprintf(buf + pos, size - pos,
        "\"ai\":{"
        "\"person_prob\":%.3f,"
        "\"threshold\":%.1f,"
        "\"person_detected\":%d"
        "},",
        ai_person_prob, 0.6f, (ai_person_prob >= 0.6f) ? 1 : 0);

    /* MQ-4 燃气 (ADC) */
    extern ADC_HandleTypeDef hadc1;
    uint16_t mq4_raw = 0;
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK) {
        mq4_raw = HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);
    float mq4_voltage = (mq4_raw * 3.3f) / 65536.0f;
    pos += snprintf(buf + pos, size - pos,
        "\"mq4\":{"
        "\"adc_raw\":%d,"
        "\"voltage\":%.3f"
        "},",
        mq4_raw, mq4_voltage);

    /* 系统信息 */
    pos += snprintf(buf + pos, size - pos,
        "\"system\":{"
        "\"uptime\":%lu,"
        "\"low_power\":%d"
        "}",
        (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ),
        g_low_power_active);

    pos += snprintf(buf + pos, size - pos, "}");
    return pos;
}

uint16_t HTTP_BuildHealthJson(char *buf, uint16_t size)
{
    extern float ai_person_prob;
    extern uint8_t openmv_fatigue_on;
    extern uint8_t openmv_posture_on;

    int pos = 0;
    pos += snprintf(buf + pos, size - pos, "{");

    pos += snprintf(buf + pos, size - pos,
        "\"person_present\":%d,"
        "\"person_prob\":%.3f,"
        "\"posture_on\":%d,"
        "\"posture_warning\":0,"
        "\"fatigue_on\":%d,"
        "\"fatigue_warning\":0,"
        "\"low_power_active\":%d,"
        "\"ai_threshold\":%.1f,"
        "\"wake_count\":%d",
        (ai_person_prob >= 0.6f) ? 1 : 0,
        ai_person_prob,
        openmv_posture_on,
        openmv_fatigue_on,
        g_low_power_active,
        0.6f,
        5);

    pos += snprintf(buf + pos, size - pos, "}");
    return pos;
}

uint16_t HTTP_BuildStatusJson(char *buf, uint16_t size)
{
    /* 获取时间数据 */
    ESP_DataStore_t *store = ESP_GetDataStore();
    LD2410_Data_t *radar = LD2410_GetData();

    int pos = 0;
    pos += snprintf(buf + pos, size - pos, "{");

    /* 传感器概览 */
    pos += snprintf(buf + pos, size - pos,
        "\"temperature\":%.1f,"
        "\"humidity\":%.1f,"
        "\"person_present\":%d,"
        "\"person_prob\":%.3f,",
        aht20_temperature, aht20_humidity,
        (ai_person_prob >= 0.6f) ? 1 : 0,
        ai_person_prob);

    /* 时间 */
    if (store->time_valid) {
        pos += snprintf(buf + pos, size - pos,
            "\"time\":{"
            "\"year\":%d,\"month\":%d,\"day\":%d,"
            "\"hour\":%d,\"minute\":%d,\"second\":%d,\"weekday\":%d"
            "},",
            store->time.year, store->time.month, store->time.day,
            store->time.hour, store->time.minute, store->time.second,
            store->time.weekday);
    } else {
        pos += snprintf(buf + pos, size - pos, "\"time\":null,");
    }

    /* 天气 */
    if (store->weather_valid) {
        pos += snprintf(buf + pos, size - pos,
            "\"weather\":{"
            "\"temp\":%.1f,\"humidity\":%d,"
            "\"desc\":\"%s\",\"sunrise\":\"%s\""
            "},",
            store->weather.temperature / 10.0f,
            store->weather.humidity,
            store->weather.description,
            store->weather.sunrise);
    } else {
        pos += snprintf(buf + pos, size - pos, "\"weather\":null,");
    }

    /* 设备信息 */
    pos += snprintf(buf + pos, size - pos,
        "\"device\":{"
        "\"ip\":\"%s\","
        "\"ssid\":\"%s\","
        "\"rssi\":%d,"
        "\"uptime\":%lu,"
        "\"low_power\":%d"
        "}",
        store->ip, store->ssid, store->rssi,
        (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ),
        g_low_power_active);

    pos += snprintf(buf + pos, size - pos, "}");
    return pos;
}

uint16_t HTTP_BuildConfigJson(char *buf, uint16_t size)
{
    int pos = 0;
    pos += snprintf(buf + pos, size - pos, "{");

    /* 显示参数 (来自 TouchGFXConfiguration.cpp:38) */
    pos += snprintf(buf + pos, size - pos,
        "\"display\":{"
        "\"width\":480,"
        "\"height\":320,"
        "\"bpp\":16,"
        "\"type\":\"ST7789\","
        "\"interface\":\"SPI1\""
        "},");

    /* MCU 参数 (来自 main.c SystemClock_Config) */
    pos += snprintf(buf + pos, size - pos,
        "\"mcu\":{"
        "\"model\":\"STM32H743VIT6\","
        "\"core\":\"Cortex-M7\","
        "\"sysclk_mhz\":480,"
        "\"hclk_mhz\":240,"
        "\"apb1_mhz\":120,"
        "\"apb2_mhz\":120"
        "},");

    /* QSPI Flash (来自 QSPI_Flash.h) */
    pos += snprintf(buf + pos, size - pos,
        "\"qspi_flash\":{"
        "\"model\":\"W25Q64\","
        "\"size_mb\":8,"
        "\"jedec_id\":\"0xEF4018\","
        "\"page_size\":256,"
        "\"address\":\"0x90000000\""
        "},");

    /* AI 参数 (来自 freertos.c) */
    pos += snprintf(buf + pos, size - pos,
        "\"ai\":{"
        "\"model\":\"ld2410_person\","
        "\"threshold\":0.6,"
        "\"wake_count\":5,"
        "\"input_features\":[\"motion_dist\",\"static_dist\",\"motion_exist\",\"static_exist\",\"io\"]"
        "},");

    /* FreeRTOS 参数 (来自 FreeRTOSConfig.h) */
    pos += snprintf(buf + pos, size - pos,
        "\"freertos\":{"
        "\"version\":\"V10.6.2\","
        "\"tick_rate_hz\":1000,"
        "\"max_priorities\":56,"
        "\"total_heap\":81920,"
        "\"min_stack\":128"
        "},");

    /* 传感器地址 (来自各 BSP 头文件) */
    pos += snprintf(buf + pos, size - pos,
        "\"sensors\":{"
        "\"aht20_i2c_addr\":\"0x38\","
        "\"bh1750_i2c_addr\":\"0x46\","
        "\"ld2410_protocol\":\"F4F3F2F1...F8F7F6F5\","
        "\"asrpro_protocol\":\"HEX:AA...55\","
        "\"openmv_protocol\":\"AABB...55\""
        "},");

    /* WiFi (来自 ESP32C3.h) */
    pos += snprintf(buf + pos, size - pos,
        "\"wifi\":{"
        "\"ssid\":\"WIFI_ESP\","
        "\"module\":\"ESP32C3\","
        "\"uart\":\"USART2\","
        "\"baudrate\":115200,"
        "\"weather_api\":\"wttr.in\","
        "\"deepseek_model\":\"deepseek-reasoner\""
        "},");

    /* GPIO 引脚 (来自 main.h) */
    pos += snprintf(buf + pos, size - pos,
        "\"gpio\":{"
        "\"lcd_cs\":\"PE4\","
        "\"lcd_dc\":\"PE5\","
        "\"lcd_rst\":\"PE6\","
        "\"lcd_led\":\"PE0\","
        "\"led_r\":\"PC0\","
        "\"led_g\":\"PC1\","
        "\"led_b\":\"PC2\","
        "\"buzzer\":\"PA2\","
        "\"motor\":\"PA3\","
        "\"mq4_adc\":\"PA4\""
        "},");

    /* 屏幕命令 (来自 ASRPRO.h ASRPRO_ScreenCmd_t) */
    pos += snprintf(buf + pos, size - pos,
        "\"screen_commands\":["
        "\"HOME\",\"STUDY\",\"SLEEP\",\"TIMER\","
        "\"MORE\",\"TEMP\",\"BRON\",\"BROF\","
        "\"HLTH\",\"PTON\",\"PTOF\",\"FTON\",\"FTOF\""
        "],");

    /* 固件版本 */
    pos += snprintf(buf + pos, size - pos,
        "\"firmware\":{"
        "\"touchgfx\":\"4.25.0\","
        "\"cube_ai\":\"2.2.0\","
        "\"hal\":\"STM32Cube FW_H7 V1.13.0\""
        "}");

    pos += snprintf(buf + pos, size - pos, "}");
    return pos;
}

/* ======================== 控制命令执行 ======================== */

/**
 * @brief  执行控制命令 (来自微信小程序 POST /api/control)
 */
uint8_t HTTP_ExecControlCmd(const char *cmd)
{
    if (!cmd) return 1;

    /* 屏幕导航命令 - 与 ASRPRO_ScreenCmd_t 对应 */
    if (strcmp(cmd, "HOME") == 0) {
        uart_send("[HTTP] CMD: HOME -> Screen switch\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_HOME);
    }
    else if (strcmp(cmd, "STUDY") == 0) {
        uart_send("[HTTP] CMD: STUDY -> Focus mode\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_STUDY);
    }
    else if (strcmp(cmd, "SLEEP") == 0) {
        uart_send("[HTTP] CMD: SLEEP -> Sleep mode\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_SLEEP);
    }
    else if (strcmp(cmd, "TIMER") == 0) {
        uart_send("[HTTP] CMD: TIMER -> Start timer\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_TIMER);
    }
    else if (strcmp(cmd, "MORE") == 0) {
        uart_send("[HTTP] CMD: MORE -> Screen1\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_MORE);
    }
    else if (strcmp(cmd, "TEMP") == 0) {
        uart_send("[HTTP] CMD: TEMP -> Screen2\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_TEMP);
    }
    else if (strcmp(cmd, "BRON") == 0) {
        uart_send("[HTTP] CMD: Auto brightness ON\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_BRON);
    }
    else if (strcmp(cmd, "BROF") == 0) {
        uart_send("[HTTP] CMD: Auto brightness OFF\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_BROF);
    }
    else if (strcmp(cmd, "HLTH") == 0) {
        uart_send("[HTTP] CMD: HLTH -> Screen3\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_HLTH);
    }
    else if (strcmp(cmd, "PTON") == 0) {
        uart_send("[HTTP] CMD: Posture ON\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_PTON);
    }
    else if (strcmp(cmd, "PTOF") == 0) {
        uart_send("[HTTP] CMD: Posture OFF\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_PTOF);
    }
    else if (strcmp(cmd, "FTON") == 0) {
        uart_send("[HTTP] CMD: Fatigue ON\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_FTON);
    }
    else if (strcmp(cmd, "FTOF") == 0) {
        uart_send("[HTTP] CMD: Fatigue OFF\r\n");
        extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
        ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_FTOF);
    }
    /* LED 控制 */
    else if (strncmp(cmd, "LED:", 4) == 0) {
        /* 格式: LED:RRGGBB (如 LED:FF0000 = 红色) */
        uart_send("[HTTP] CMD: LED=%s\r\n", cmd + 4);
        // 解析并设置 RGB LED (通过 PWM 占空比)
    }
    /* 蜂鸣器 */
    else if (strcmp(cmd, "BUZZER") == 0) {
        uart_send("[HTTP] CMD: BUZZER triggered\r\n");
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
        osDelay(200);
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
    }
    /* 唤醒设备 (退出低功耗) */
    else if (strcmp(cmd, "WAKE") == 0) {
        uart_send("[HTTP] CMD: Force WAKE\r\n");
        g_low_power_active = 0;
    }
    else {
        uart_send("[HTTP] CMD: Unknown '%s'\r\n", cmd);
        return 1;
    }

    return 0;
}

/**
 * @brief  设置参数 (POST /api/settings)
 */
uint8_t HTTP_SetParameter(const char *key, const char *value)
{
    if (!key || !value) return 1;

    uart_send("[HTTP] SET: %s = %s\r\n", key, value);

    /* 亮度设置 */
    if (strcmp(key, "brightness") == 0) {
        uint8_t percent = (uint8_t)atoi(value);
        if (percent > 100) percent = 100;
        extern void LCD_SetBrightness(uint8_t percent);
        LCD_SetBrightness(percent);
        return 0;
    }

    /* 自动亮度开关 */
    if (strcmp(key, "auto_brightness") == 0) {
        bh1750_auto_enabled = (strcmp(value, "1") == 0 || strcmp(value, "true") == 0) ? 1 : 0;
        uart_send("[HTTP] Auto brightness: %d\r\n", bh1750_auto_enabled);
        return 0;
    }

    /* 低功耗模式 */
    if (strcmp(key, "low_power") == 0) {
        if (strcmp(value, "1") == 0 || strcmp(value, "true") == 0) {
            g_low_power_active = 1;
            uart_send("[HTTP] Low power: ON\r\n");
        } else {
            g_low_power_active = 0;
            uart_send("[HTTP] Low power: OFF\r\n");
        }
        return 0;
    }

    return 1;
}

/* ======================== HTTP 路由处理 ======================== */

/**
 * @brief  解析 HTTP 请求行
 */
static HttpMethod_t ParseMethod(const char *req)
{
    if (strncmp(req, "GET ", 4) == 0)    return HTTP_METHOD_GET;
    if (strncmp(req, "POST ", 5) == 0)   return HTTP_METHOD_POST;
    if (strncmp(req, "OPTIONS ", 8) == 0) return HTTP_METHOD_GET; /* 作为 GET 处理 */
    return HTTP_METHOD_UNKNOWN;
}

/**
 * @brief  解析 URL 路径
 */
static void ParsePath(const char *req, char *path, uint16_t max_len)
{
    /* 跳过方法名 */
    const char *start = strchr(req, ' ');
    if (!start) { path[0] = '/'; path[1] = '\0'; return; }
    start++; /* 跳过空格 */

    const char *end = strchr(start, ' ');
    if (!end) { path[0] = '/'; path[1] = '\0'; return; }

    uint16_t len = (uint16_t)(end - start);
    if (len >= max_len) len = max_len - 1;

    memcpy(path, start, len);
    path[len] = '\0';
}

/**
 * @brief  处理 HTTP 请求并返回响应
 */
char* HTTP_Server_HandleRequest(const char *request_data)
{
    if (!request_data || strlen(request_data) < 4) {
        return BuildErrorResponse(HTTP_STATUS_BAD_REQUEST, "Empty request");
    }

    /* OPTIONS 预检 */
    if (strncmp(request_data, "OPTIONS", 7) == 0) {
        return BuildCorsResponse();
    }

    /* 解析请求 */
    HttpMethod_t method = ParseMethod(request_data);
    if (method == HTTP_METHOD_UNKNOWN) {
        return BuildErrorResponse(HTTP_STATUS_BAD_REQUEST, "Unknown method");
    }

    char path[HTTP_MAX_PATH_LEN] = {0};
    ParsePath(request_data, path, sizeof(path));

    /* 查找 JSON body (POST) */
    const char *body = NULL;
    if (method == HTTP_METHOD_POST) {
        body = strstr(request_data, "\r\n\r\n");
        if (body) body += 4; /* 跳过 \r\n\r\n */
        if (body && strlen(body) == 0) body = NULL;
    }

    uart_send("[HTTP] %s %s\r\n", method == HTTP_METHOD_GET ? "GET" : "POST", path);

    /* ============ 路由表 ============ */

    /* GET /api/status - 设备状态总览 */
    if (method == HTTP_METHOD_GET && strcmp(path, "/api/status") == 0) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        uint16_t len = HTTP_BuildStatusJson(g_resp_body, sizeof(g_resp_body));
        return BuildJsonResponse(len);
    }

    /* GET /api/sensors - 传感器详细数据 */
    if (method == HTTP_METHOD_GET && strcmp(path, "/api/sensors") == 0) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        uint16_t len = HTTP_BuildSensorJson(g_resp_body, sizeof(g_resp_body));
        return BuildJsonResponse(len);
    }

    /* GET /api/health - 健康监测 */
    if (method == HTTP_METHOD_GET && strcmp(path, "/api/health") == 0) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        uint16_t len = HTTP_BuildHealthJson(g_resp_body, sizeof(g_resp_body));
        return BuildJsonResponse(len);
    }

    /* GET /api/config - 设备配置参数 */
    if (method == HTTP_METHOD_GET && strcmp(path, "/api/config") == 0) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        uint16_t len = HTTP_BuildConfigJson(g_resp_body, sizeof(g_resp_body));
        return BuildJsonResponse(len);
    }

    /* POST /api/control - 发送控制命令 */
    if (method == HTTP_METHOD_POST && strcmp(path, "/api/control") == 0) {
        if (body) {
            /* 解析 JSON: {"cmd": "HOME"} */
            const char *cmd_start = strstr(body, "\"cmd\"");
            if (cmd_start) {
                cmd_start = strchr(cmd_start, ':');
                if (cmd_start) {
                    cmd_start++; /* 跳过 : */
                    /* 跳过空格和引号 */
                    while (*cmd_start == ' ' || *cmd_start == '"') cmd_start++;
                    char cmd[32] = {0};
                    const char *cmd_end = strchr(cmd_start, '"');
                    if (cmd_end) {
                        uint16_t cmd_len = (uint16_t)(cmd_end - cmd_start);
                        if (cmd_len >= sizeof(cmd)) cmd_len = sizeof(cmd) - 1;
                        memcpy(cmd, cmd_start, cmd_len);
                        cmd[cmd_len] = '\0';

                        if (HTTP_ExecControlCmd(cmd) == 0) {
                            memset(g_resp_body, 0, sizeof(g_resp_body));
                            int len = snprintf(g_resp_body, sizeof(g_resp_body),
                                "{\"success\":true,\"cmd\":\"%s\"}", cmd);
                            return BuildJsonResponse(len);
                        }
                    }
                }
            }
        }
        return BuildErrorResponse(HTTP_STATUS_BAD_REQUEST, "Missing or invalid cmd");
    }

    /* POST /api/settings - 设置参数 */
    if (method == HTTP_METHOD_POST && strcmp(path, "/api/settings") == 0) {
        if (body) {
            /* 简单解析: {"key":"value"} */
            const char *k = strstr(body, "\"key\"");
            const char *v = strstr(body, "\"value\"");
            if (k && v) {
                k = strchr(k, ':');
                v = strchr(v, ':');
                if (k && v) {
                    k++; v++;
                    while (*k == ' ' || *k == '"') k++;
                    while (*v == ' ' || *v == '"') v++;
                    char key[32] = {0}, value[32] = {0};
                    const char *ke = strchr(k, '"');
                    const char *ve = strchr(v, '"');
                    if (ke && ve) {
                        memcpy(key, k, (uint16_t)(ke - k));
                        memcpy(value, v, (uint16_t)(ve - v));

                        if (HTTP_SetParameter(key, value) == 0) {
                            memset(g_resp_body, 0, sizeof(g_resp_body));
                            int len = snprintf(g_resp_body, sizeof(g_resp_body),
                                "{\"success\":true,\"key\":\"%s\",\"value\":\"%s\"}", key, value);
                            return BuildJsonResponse(len);
                        }
                    }
                }
            }
        }
        return BuildErrorResponse(HTTP_STATUS_BAD_REQUEST, "Missing key/value");
    }

    /* GET /api/ping - 健康检查 */
    if (method == HTTP_METHOD_GET && strcmp(path, "/api/ping") == 0) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        int len = snprintf(g_resp_body, sizeof(g_resp_body),
            "{\"status\":\"ok\",\"uptime\":%lu,\"version\":\"1.0.0\"}",
            (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ));
        return BuildJsonResponse(len);
    }

    /* 根路径 - 返回 API 列表 */
    if (method == HTTP_METHOD_GET && (strcmp(path, "/") == 0 || strcmp(path, "/api") == 0)) {
        memset(g_resp_body, 0, sizeof(g_resp_body));
        int len = snprintf(g_resp_body, sizeof(g_resp_body),
            "{"
            "\"name\":\"Smart Desktop Assistant API\","
            "\"version\":\"1.0.0\","
            "\"endpoints\":["
            "\"GET /api/status\","
            "\"GET /api/sensors\","
            "\"GET /api/health\","
            "\"GET /api/config\","
            "\"GET /api/ping\","
            "\"POST /api/control\","
            "\"POST /api/settings\""
            "]"
            "}");
        return BuildJsonResponse(len);
    }

    return BuildErrorResponse(HTTP_STATUS_NOT_FOUND, "Endpoint not found");
}

/* ======================== HTTP Server 初始化和任务 ======================== */

/**
 * @brief  初始化 HTTP Server
 * @note   调用 ESP32 AT 命令启动 TCP Server
 */
uint8_t HTTP_Server_Init(void)
{
    uart_send("[HTTP] Initializing HTTP Server on port %d...\r\n", HTTP_SERVER_PORT);

    /* 等待 WiFi 连接就绪 */
    ESP_DataStore_t *store = ESP_GetDataStore();
    uint8_t retry = 0;
    while (strlen(store->ip) == 0 && retry < 30) {
        osDelay(1000);
        retry++;
    }

    if (strlen(store->ip) == 0) {
        uart_send("[HTTP] ERROR: WiFi not connected!\r\n");
        return ESP_ERR_WIFI_FAIL;
    }

    uart_send("[HTTP] WiFi OK, IP: %s\r\n", store->ip);

    /* 启动 TCP Server (AT+CIPSERVER=1,80) */
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%d", HTTP_SERVER_PORT);
    if (ESP_SendCmd(cmd, "OK", ESP_TIMEOUT_MEDIUM) != ESP_OK) {
        uart_send("[HTTP] ERROR: Failed to start TCP server!\r\n");
        return ESP_ERR_AT_FAIL;
    }

    g_server_start_tick = xTaskGetTickCount();
    uart_send("[HTTP] TCP Server started on port %d\r\n", HTTP_SERVER_PORT);
    uart_send("[HTTP] API available at: http://%s:%d/api\r\n", store->ip, HTTP_SERVER_PORT);

    return ESP_OK;
}

/**
 * @brief  HTTP Server 任务
 * @note   周期性检查是否有 HTTP 请求到达
 *         依赖于 ESP32 的 +IPD 数据接收机制
 */
void HTTP_Server_Task(void *argument)
{
    /* 等待 WiFi 连接 */
    while (g_low_power_active) {
        osDelay(1000);
    }

    /* 初始化 HTTP Server */
    if (HTTP_Server_Init() != ESP_OK) {
        uart_send("[HTTP] Server init failed, restarting...\r\n");
        osDelay(5000);
        /* 重试 */
        while (HTTP_Server_Init() != ESP_OK) {
            osDelay(10000);
        }
    }

    /* 主循环: 处理来自 ESP32 的 +IPD 数据 */
    for (;;) {
        const char *response = ESP_GetResponse();

        /* 检查是否有 +IPD 数据 (incoming HTTP request) */
        if (strlen(response) > 0) {
            const char *ipd = strstr(response, "+IPD,");
            if (ipd) {
                /* 找到 HTTP 请求内容 (+IPD,<len>:<data>) */
                const char *data_start = strchr(ipd, ':');
                if (data_start) {
                    data_start++; /* 跳过冒号 */
                    /* 跳过可能的空格 */
                    while (*data_start == ' ') data_start++;

                    /* 处理请求并获取响应 */
                    char *http_resp = HTTP_Server_HandleRequest(data_start);

                    if (http_resp) {
                        /* 发送响应 (AT+CIPSEND=<len>) */
                        uint16_t resp_len = strlen(http_resp);
                        char send_cmd[32];
                        snprintf(send_cmd, sizeof(send_cmd), "AT+CIPSEND=0,%d", resp_len);

                        if (ESP_SendCmd(send_cmd, ">", ESP_TIMEOUT_SHORT) == ESP_OK) {
                            /* 发送响应数据 */
                            ESP_SendRaw(http_resp);
                            osDelay(50);
                        }

                        /* 关闭连接 */
                        ESP_SendCmd("AT+CIPCLOSE=0", "OK", ESP_TIMEOUT_SHORT);
                    }
                }
            }
            ESP_ClearResponse();
        }

        osDelay(100); /* 100ms 轮询 */
    }
}

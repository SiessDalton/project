/**
 ******************************************************************************
 * @file    onenet_cloud.c
 * @brief   OneNET 云平台 MQTT 接入 — 裸 TCP + MQTT v3.1.1 协议栈
 *
 *   整体流程:
 *     1. 等待 WiFi 获取 IP
 *     2. AT+CIPSTART 建立 TCP 连接到 mqttstls.heclouds.com:1883
 *     3. 手动构造 MQTT CONNECT 报文并通过 TCP 发送
 *     4. 验证 CONNACK
 *     5. 手动构造 MQTT SUBSCRIBE 报文订阅命令 Topic
 *     6. 每 5 秒构造 PUBLISH 报文上报传感器数据
 *     7. 从 +IPD 数据中解析 MQTT PUBLISH 获取云端命令
 *     8. 每 KeepAlive/2 发送 PINGREQ 保活
 *
 *   不依赖 ESP32 AT 的 MQTT 指令 (AT+MQTTUSERCFG 等),
 *   仅使用 AT+CIPSTART / AT+CIPSEND / AT+CIPCLOSE 三个基础 TCP 命令。
 *   兼容所有 ESP32 AT 固件版本。
 ******************************************************************************
 */

#include "main.h"
#include "onenet_cloud.h"
#include "./BSP/AHT20/AHT20.h"
#include "./BSP/BH1750/BH1750.h"
#include "./BSP/LD2410/ld2410.h"
#include "./BSP/ASRPRO/ASRPRO.h"
#include "./BSP/USART/USART_Test.h"
#include "app_x-cube-ai.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

/* ======================== 外部变量 ======================== */

extern UART_HandleTypeDef   huart2;
extern osMutexId_t          espTxMutexHandle;
extern osMutexId_t          adc1MutexHandle;  /* ADC1 互斥锁 */
extern ADC_HandleTypeDef    hadc1;
extern volatile float       aht20_temperature;
extern volatile float       aht20_humidity;
extern volatile uint8_t     bh1750_auto_enabled;
extern volatile uint8_t     g_low_power_active;
extern float                ai_person_prob;
extern void                 ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);

/* ======================== FreeRTOS 任务属性 ======================== */

osThreadId_t onenetTaskHandle;
const osThreadAttr_t onenetTask_attributes = {
    .name = "onenetMqtt",
    .stack_size = 1536 * 4,           /* 6KB足够了: MQTT报文最大2KB + 临时变量 */
    .priority = (osPriority_t) osPriorityNormal,
};

/* ======================== 内部类型 ======================== */

/* MQTT 报文类型 (v3.1.1) */
typedef enum {
    MQTT_CONNECT     = 0x10,
    MQTT_CONNACK     = 0x20,
    MQTT_PUBLISH     = 0x30,
    MQTT_PUBACK      = 0x40,
    MQTT_SUBSCRIBE   = 0x82,
    MQTT_SUBACK      = 0x90,
    MQTT_PINGREQ     = 0xC0,
    MQTT_PINGRESP    = 0xD0,
    MQTT_DISCONNECT  = 0xE0,
} MqttPktType_t;

/* ======================== 内部变量 ======================== */

static OneNet_State_t    g_state    = ONENET_STATE_WIFI_WAIT;
static OneNet_CmdCallback_t g_cmd_cb = NULL;
static uint8_t           g_mqtt_buf[ONENET_MQTT_PKT_MAX];
static uint8_t           g_tcp_rx_buf[ONENET_TCP_RX_BUF_SIZE];
static uint16_t          g_packet_id = 1;
static uint32_t          g_last_pub_tick = 0;
static uint32_t          g_last_ping_tick = 0;
static uint8_t           g_fail_cnt = 0;
static uint32_t          g_connected_since = 0;  /* 本次稳定连接开始时刻, 0=未稳定连接 */

/* ======================== 内部函数声明 ======================== */

/* TCP 传输层 */
static uint8_t  tcp_open(const char *host, uint16_t port);
static void     tcp_close(void);
static uint8_t  tcp_send(const uint8_t *data, uint16_t len);
static int16_t  tcp_recv(uint8_t *buf, uint16_t buf_size, uint32_t timeout_ms);

/* MQTT 报文构造 */
static uint16_t mqtt_encode_remlen(uint32_t len, uint8_t *out);
static void     mqtt_write_uint16(uint8_t *buf, uint16_t pos, uint16_t val);
static uint16_t mqtt_write_string(uint8_t *buf, uint16_t pos, const char *str);
static uint16_t mqtt_build_connect(void);
static uint16_t mqtt_build_publish(const char *topic, const char *payload);
static uint16_t mqtt_build_subscribe(const char *topic);
static uint16_t mqtt_build_pingreq(void);

/* MQTT 报文解析 */
static uint8_t  mqtt_parse_connack(const uint8_t *data, uint16_t len);
static uint8_t  mqtt_parse_suback(const uint8_t *data, uint16_t len);
static uint8_t  mqtt_handle_rx_publish(const uint8_t *data, uint16_t len);

/* 命令处理 */
static void     onenet_dispatch_cmd(const char *cmd_json, const char *topic);

/* 工具 */
static void     onenet_log(const char *fmt, ...);

/* ======================== 工具函数 ======================== */

static void onenet_log(const char *fmt, ...)
{
    char buf[160];
    va_list args;
    int n = snprintf(buf, sizeof(buf), "[MQTT] ");
    va_start(args, fmt);
    n += vsnprintf(buf + n, sizeof(buf) - n, fmt, args);
    va_end(args);
    if (n > 0 && n < (int)sizeof(buf) - 2) {
        buf[n++] = '\r'; buf[n++] = '\n'; buf[n] = '\0';
        extern UART_HandleTypeDef huart1;
        HAL_UART_Transmit(&huart1, (uint8_t *)buf, n, 100);
    }
}

/* ======================== TCP 传输层 ======================== */

/**
 * @brief  建立 TCP 连接
 * @note   AT+CIPSTART="TCP","host",port → 等待 CONNECT
 */
static uint8_t tcp_open(const char *host, uint16_t port)
{
    char cmd[128];

    /* 快速清理 */
    ESP_SendRaw("AT+CIPCLOSE\r\n");
    osDelay(300);
    ESP_ClearResponse();

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"SSL\",\"%s\",%d", host, port);
    onenet_log("TCP connect %s:%d", host, port);

    ESP_SendRaw(cmd);

    /* 8秒超时, 快速失败让外层重试 */
    uint32_t start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < 8000) {
        const char *resp = ESP_GetResponse();
        if (strstr(resp, "CONNECT") || strstr(resp, "ALREADY CONNECTED")) {
            osDelay(100);
            onenet_log("TCP connected");
            return ESP_OK;
        }
        if (strstr(resp, "\r\nERROR\r\n")) {
            onenet_log("TCP ERROR");
            return ESP_ERR_AT_FAIL;
        }
        osDelay(150);
    }

    onenet_log("TCP timeout");
    return ESP_ERR_TIMEOUT;
}

/**
 * @brief  关闭 TCP 连接
 */
static void tcp_close(void)
{
    ESP_SendCmd("AT+CIPCLOSE", "OK", ESP_TIMEOUT_SHORT);
}

/**
 * @brief  通过 TCP 发送数据
 * @note   AT+CIPSEND=<len> → 等待 '>' → 发送二进制数据 → 等待 SEND OK
 */
static uint8_t tcp_send(const uint8_t *data, uint16_t len)
{
    char cmd[32];
    uint32_t start;

    if (len == 0) return ESP_OK;

    /* 步骤1: AT+CIPSEND=<len> */
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d", len);
    ESP_ClearResponse();
    ESP_SendRaw(cmd);

    /* 等待 '>' 提示符 (直接在响应缓冲区中轮询, '>' 不带换行不会触发信号量) */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < 5000) {
        if (strstr(ESP_GetResponse(), ">")) break;
        if (strstr(ESP_GetResponse(), "ERROR") || strstr(ESP_GetResponse(), "FAIL")) {
            onenet_log("CIPSEND rejected");
            return ESP_ERR_AT_FAIL;
        }
        osDelay(10);
    }

    if ((osKernelGetTickCount() - start) >= 5000) {
        onenet_log("CIPSEND '>' timeout");
        return ESP_ERR_TIMEOUT;
    }

    /* 步骤2: 发送二进制数据 (线程安全) */
    ESP_ClearResponse();
    if (osMutexAcquire(espTxMutexHandle, 200) == osOK) {
        HAL_UART_Transmit(&huart2, (uint8_t *)data, len, 5000);
        osMutexRelease(espTxMutexHandle);
    }

    /* 步骤3: 等待 SEND OK */
    start = osKernelGetTickCount();
    while ((osKernelGetTickCount() - start) < 5000) {
        const char *resp = ESP_GetResponse();
        if (strstr(resp, "SEND OK")) return ESP_OK;
        if (strstr(resp, "ERROR") || strstr(resp, "FAIL") || strstr(resp, "SEND FAIL")) {
            onenet_log("SEND failed");
            return ESP_ERR_AT_FAIL;
        }
        osDelay(20);
    }

    onenet_log("SEND OK timeout");
    return ESP_ERR_TIMEOUT;
}

/**
 * @brief  从 TCP 接收数据 (检查 +IPD 标记)
 * @note   ESP32 AT 接收到 TCP 数据时输出: +IPD,<len>:<binary_data>
 * @retval >0 = 接收到的字节数, 0 = 无数据, -1 = 错误
 */
static int16_t tcp_recv(uint8_t *buf, uint16_t buf_size, uint32_t timeout_ms)
{
    uint32_t start = osKernelGetTickCount();

    while ((osKernelGetTickCount() - start) < timeout_ms) {
        const char *resp = ESP_GetResponse();
        if (strlen(resp) == 0) { osDelay(50); continue; }

        /* 查找 +IPD,<len>: */
        const char *ipd = strstr(resp, "+IPD,");
        if (!ipd) {
            /* 检查连接是否断开 */
            if (strstr(resp, "CLOSED") || strstr(resp, "ERROR")) {
                return -1;
            }
            osDelay(50);
            continue;
        }

        /* 解析长度 */
        ipd += 5; /* 跳过 "+IPD," */
        uint16_t data_len = (uint16_t)atoi(ipd);

        /* 找到冒号 */
        const char *colon = strchr(ipd, ':');
        if (!colon) { osDelay(50); continue; }
        colon++;

        /* 等待剩余数据到达 */
        osDelay(data_len > 128 ? 200 : 80);

        /* 复制数据 (重新获取响应指针, 因为缓冲区可能被刷新) */
        const char *latest = ESP_GetResponse();
        const char *latest_ipd = strstr(latest, "+IPD,");
        if (!latest_ipd) { osDelay(50); continue; }
        const char *latest_colon = strchr(latest_ipd + 5, ':');
        if (!latest_colon) { osDelay(50); continue; }
        latest_colon++;

        uint16_t copy_len = data_len;
        if (copy_len > buf_size) copy_len = buf_size;
        memcpy(buf, (uint8_t *)latest_colon, copy_len);

        /* 清除已处理的 +IPD (防止重复处理) */
        ESP_ClearResponse();

        return (int16_t)copy_len;
    }

    return 0;
}

/* ======================== MQTT 编码工具 ======================== */

/**
 * @brief  编码 MQTT 剩余长度 (可变长度编码, 每字节低7位有效)
 * @retval 编码后的字节数
 */
static uint16_t mqtt_encode_remlen(uint32_t len, uint8_t *out)
{
    uint16_t i = 0;
    do {
        uint8_t byte = (uint8_t)(len & 0x7F);
        len >>= 7;
        if (len > 0) byte |= 0x80;
        out[i++] = byte;
    } while (len > 0 && i < 4);
    return i;
}

/**
 * @brief  写入大端 uint16
 */
static void mqtt_write_uint16(uint8_t *buf, uint16_t pos, uint16_t val)
{
    buf[pos]     = (uint8_t)((val >> 8) & 0xFF);
    buf[pos + 1] = (uint8_t)(val & 0xFF);
}

/**
 * @brief  写入 MQTT 字符串 (2字节长度 + 内容)
 * @retval 写入后的新位置
 */
static uint16_t mqtt_write_string(uint8_t *buf, uint16_t pos, const char *str)
{
    uint16_t slen = (uint16_t)strlen(str);
    mqtt_write_uint16(buf, pos, slen);
    memcpy(buf + pos + 2, str, slen);
    return pos + 2 + slen;
}

/* ======================== MQTT 报文构造 ======================== */

/**
 * @brief  构造 MQTT CONNECT 报文 (v3.1.1)
 *
 *  固定头:   10 (CONNECT)
 *  剩余长度:  var_header_len + payload_len
 *  可变头:
 *    协议名: 00 04 "MQTT"
 *    协议级别: 04
 *    连接标志: C2 (CleanSession | Username | Password)
 *    KeepAlive: 00 3C (60s)
 *  载荷:
 *    ClientID: len(2) + "ESP32C3"
 *    Username: len(2) + "EQF7B42AP6"
 *    Password: len(2) + "auth_key"
 *
 * @retval 报文总长度
 */
static uint16_t mqtt_build_connect(void)
{
    uint8_t *pkt = g_mqtt_buf;
    uint16_t pos = 0;

    /* --- 可变头 --- */
    uint8_t var_header[10];
    uint16_t vh_pos = 0;

    /* 协议名: MQTT */
    mqtt_write_uint16(var_header, vh_pos, 4); vh_pos += 2;
    memcpy(var_header + vh_pos, "MQTT", 4);   vh_pos += 4;
    /* 协议级别 */
    var_header[vh_pos++] = 0x04;
    /* 连接标志: CleanSession=1, Username=1, Password=1, QoS=0 */
    var_header[vh_pos++] = 0xC2;
    /* KeepAlive: 60 秒 */
    mqtt_write_uint16(var_header, vh_pos, ONENET_KEEPALIVE_SEC);
    vh_pos += 2;

    /* --- 载荷 (编码后计算) --- */
    uint8_t  payload[512];
    uint16_t pl_pos = 0;
    pl_pos = mqtt_write_string(payload, pl_pos, ONENET_DEVICE_NAME);  /* Client ID */
    pl_pos = mqtt_write_string(payload, pl_pos, ONENET_PRODUCT_ID);  /* Username */
    pl_pos = mqtt_write_string(payload, pl_pos, ONENET_MQTT_PASSWORD);  /* Password = Token */

    uint32_t remaining = (uint32_t)vh_pos + (uint32_t)pl_pos;

    /* --- 固定头 --- */
    pkt[pos++] = MQTT_CONNECT;
    pos += mqtt_encode_remlen(remaining, pkt + pos);

    /* --- 填充 --- */
    memcpy(pkt + pos, var_header, vh_pos);  pos += vh_pos;
    memcpy(pkt + pos, payload,    pl_pos);  pos += pl_pos;

    return pos;
}

/**
 * @brief  构造 MQTT PUBLISH 报文 (QoS 1)
 *
 *  固定头: 32 (PUBLISH, QoS1, DUP=0, Retain=0)
 *  剩余长度: topic_len + 2 + packet_id(2) + payload_len
 *  Topic: len(2) + topic_bytes
 *  PacketID: xx xx
 *  Payload: JSON
 */
static uint16_t mqtt_build_publish(const char *topic, const char *payload)
{
    uint8_t *pkt = g_mqtt_buf;
    uint16_t pos = 0;
    uint16_t topic_len = (uint16_t)strlen(topic);
    uint16_t payload_len = (uint16_t)strlen(payload);

    uint32_t remaining = 2 + (uint32_t)topic_len + 2 + (uint32_t)payload_len;

    pkt[pos++] = 0x32;  /* PUBLISH, QoS=1 */
    pos += mqtt_encode_remlen(remaining, pkt + pos);

    mqtt_write_uint16(pkt, pos, topic_len); pos += 2;
    memcpy(pkt + pos, topic, topic_len);     pos += topic_len;

    mqtt_write_uint16(pkt, pos, g_packet_id); pos += 2;
    g_packet_id++; /* 递增 Packet ID */

    memcpy(pkt + pos, payload, payload_len);  pos += payload_len;

    return pos;
}

/**
 * @brief  构造 MQTT SUBSCRIBE 报文
 *
 *  固定头: 82 (SUBSCRIBE)
 *  剩余长度: packet_id(2) + topic_len(2) + topic + qos(1)
 */
static uint16_t mqtt_build_subscribe(const char *topic)
{
    uint8_t *pkt = g_mqtt_buf;
    uint16_t pos = 0;
    uint16_t topic_len = (uint16_t)strlen(topic);

    uint32_t remaining = 2 + 2 + (uint32_t)topic_len + 1;

    pkt[pos++] = MQTT_SUBSCRIBE;  /* 0x82 */
    pos += mqtt_encode_remlen(remaining, pkt + pos);

    mqtt_write_uint16(pkt, pos, g_packet_id); pos += 2;
    g_packet_id++;

    mqtt_write_uint16(pkt, pos, topic_len); pos += 2;
    memcpy(pkt + pos, topic, topic_len);     pos += topic_len;

    pkt[pos++] = 0x01;  /* QoS = 1 */

    return pos;
}

/**
 * @brief  构造 MQTT PINGREQ 报文: C0 00
 */
static uint16_t mqtt_build_pingreq(void)
{
    g_mqtt_buf[0] = MQTT_PINGREQ;
    g_mqtt_buf[1] = 0x00;
    return 2;
}

/* ======================== MQTT 报文解析 ======================== */

/**
 * @brief  解析 CONNACK 报文
 * @note   期望: 20 02 00 00 (表示连接被接受)
 */
static uint8_t mqtt_parse_connack(const uint8_t *data, uint16_t len)
{
    if (len < 4) return 1;
    if (data[0] != MQTT_CONNACK) {
        onenet_log("Expected CONNACK(0x20), got 0x%02X", data[0]);
        return 1;
    }
    if (data[1] != 0x02) {
        onenet_log("CONNACK remlen != 2");
        return 1;
    }
    if (data[3] != 0x00) {
        onenet_log("CONNACK rejected, code=%d", data[3]);
        return 1;
    }
    return 0; /* 成功 */
}

/**
 * @brief  解析 SUBACK 报文
 * @note   期望: 90 03 <pkt_id_hi> <pkt_id_lo> <return_code>
 */
static uint8_t mqtt_parse_suback(const uint8_t *data, uint16_t len)
{
    if (len < 5) return 1;
    if (data[0] != MQTT_SUBACK) return 1;
    if (data[4] == 0x80) {
        onenet_log("SUBACK: subscription FAILED");
        return 1;
    }
    return 0; /* 成功 (return_code 0x00 或 0x01 都表示 QoS 协商成功) */
}

/**
 * @brief  处理收到的 PUBLISH 报文 (云端下发的命令)
 * @note   OneNET 命令格式: Topic = $sys/{pid}/{device}/cmd/request/{cmdid}
 *         Payload 通常为命令字符串, 如 "HOME" 或 {"cmd":"HOME"}
 */
static uint8_t mqtt_handle_rx_publish(const uint8_t *data, uint16_t len)
{
    if (len < 4) return 1;

    uint8_t  pkt_type = data[0] & 0xF0;
    if (pkt_type != 0x30) return 1;  /* 不是 PUBLISH */

    uint8_t  qos = (data[0] >> 1) & 0x03;
    uint16_t pos = 1;

    /* 解码剩余长度 */
    uint32_t remlen = 0;
    uint8_t  shift = 0;
    while (pos < len && pos < 5) {
        uint8_t byte = data[pos++];
        remlen |= (uint32_t)(byte & 0x7F) << shift;
        shift += 7;
        if ((byte & 0x80) == 0) break;
    }

    if (pos + 2 > len) return 1;

    /* 读取 Topic */
    uint16_t topic_len = ((uint16_t)data[pos] << 8) | data[pos + 1];
    pos += 2;
    if (pos + topic_len > len) return 1;

    char topic[128] = {0};
    uint16_t tcp = topic_len;
    if (tcp >= sizeof(topic)) tcp = sizeof(topic) - 1;
    memcpy(topic, data + pos, tcp);
    pos += topic_len;

    /* 跳过 Packet ID (QoS 1 才有) */
    if (qos > 0) {
        if (pos + 2 > len) return 1;
        pos += 2;
    }

    /* 剩余是 Payload (命令) */
    uint16_t payload_len = 0;
    if (pos < len) {
        payload_len = len - pos;
    }

    char cmd_buf[ONENET_CMD_BUF_SIZE] = {0};
    uint16_t cpl = payload_len;
    if (cpl >= sizeof(cmd_buf)) cpl = sizeof(cmd_buf) - 1;
    if (cpl > 0) {
        memcpy(cmd_buf, data + pos, cpl);
    }

    onenet_log("RX PUBLISH topic=%s payload=%s", topic, cmd_buf);

    /* 分发命令处理 */
    onenet_dispatch_cmd(cmd_buf, topic);

    return 0;
}

/* ======================== 命令分发 ======================== */

/**
 * @brief  将收到的命令分发给回调
 * @note   支持两种 OneNET Studio 下行格式:
 *         1. 属性设置: {"id":"xxx","params":{"cmd":{"value":"HOME"}},"version":"1.0"}
 *         2. 服务调用: {"id":"xxx","params":{"cmd":"HOME"},"version":"1.0"}
 *         也兼容旧格式: {"cmd":"HOME"}
 *         topic 中提取 service_id 或 msg id 作为 cmdid
 */
static void onenet_dispatch_cmd(const char *cmd_json, const char *topic)
{
    if (!cmd_json || strlen(cmd_json) == 0) return;

    /* 提取 cmdid: 从 topic 中解析 service/{id}/invoke 或从 JSON 中取 id */
    char cmdid[32] = {0};
    {
        /* 尝试 OneNET Studio 格式: thing/service/{service_id}/invoke */
        const char *pfx = strstr(topic, "service/");
        if (pfx) {
            pfx += 8;
            const char *slash = strchr(pfx, '/');
            uint16_t len = slash ? (uint16_t)(slash - pfx) : (uint16_t)strlen(pfx);
            if (len >= sizeof(cmdid)) len = sizeof(cmdid) - 1;
            if (len > 0) { memcpy(cmdid, pfx, len); cmdid[len] = '\0'; }
        }
    }

    /* 优先从 JSON 的 "id" 字段取 msgid 作为 cmdid */
    if (strlen(cmdid) == 0) {
        const char *id_key = strstr(cmd_json, "\"id\"");
        if (id_key) {
            const char *val = strchr(id_key, ':');
            if (val) {
                val++;
                while (*val == ' ' || *val == '"') val++;
                const char *end = strchr(val, '"');
                if (end) {
                    uint16_t cl = (uint16_t)(end - val);
                    if (cl >= sizeof(cmdid)) cl = sizeof(cmdid) - 1;
                    memcpy(cmdid, val, cl);
                    cmdid[cl] = '\0';
                }
            }
        }
    }

    /* 提取命令内容:
       格式A: {"params":{"cmd":{"value":"HOME"}}}
       格式B: {"params":{"cmd":"HOME"}}
       格式C: {"cmd":"HOME"} */
    char cmd[64] = {0};

    /* 先找 "cmd" 键 */
    const char *cmd_key = strstr(cmd_json, "\"cmd\"");
    if (!cmd_key) cmd_key = strstr(cmd_json, "\"command\"");

    if (cmd_key) {
        const char *val = strchr(cmd_key, ':');
        if (val) {
            val++;
            while (*val == ' ' || *val == '"') val++;

            /* 检查是否嵌套 {"value": ...} 格式 */
            if (strncmp(val, "{\"value\":", 9) == 0 || strncmp(val, "{\"value\": ", 10) == 0) {
                /* 提取 value 字符串 */
                const char *v = strstr(val, "\"value\"");
                if (v) {
                    v = strchr(v, ':');
                    if (v) {
                        v++;
                        while (*v == ' ' || *v == '"') v++;
                        const char *ve = strchr(v, '"');
                        if (ve) {
                            uint16_t cl = (uint16_t)(ve - v);
                            if (cl >= sizeof(cmd)) cl = sizeof(cmd) - 1;
                            memcpy(cmd, v, cl);
                        }
                    }
                }
            } else {
                /* 直接字符串值 */
                const char *end = strchr(val, '"');
                if (end) {
                    uint16_t cl = (uint16_t)(end - val);
                    if (cl >= sizeof(cmd)) cl = sizeof(cmd) - 1;
                    memcpy(cmd, val, cl);
                }
            }
        }
    }

    /* 兜底: 如果都不是 JSON, 整个 payload 当作命令 */
    if (strlen(cmd) == 0) {
        strncpy(cmd, cmd_json, sizeof(cmd) - 1);
        uint16_t cl = strlen(cmd);
        if (cl > 0 && cmd[0] == '{') {
            /* 无法解析的 JSON, 跳过 */
            onenet_log("Unparseable cmd JSON");
            return;
        }
        if (cl > 0 && cmd[0] == '"') { memmove(cmd, cmd + 1, cl); cl--; }
        if (cl > 0 && cmd[cl - 1] == '"') cmd[cl - 1] = '\0';
    }

    onenet_log("CMD: '%s' cmdid=%s", cmd, cmdid);

    if (g_cmd_cb) {
        g_cmd_cb(cmd, cmdid);
        return;
    }

    /* 默认命令处理 (无回调时) */
    if (strlen(cmd) == 0) return;

    /* 屏幕导航 — 映射到 ASRPRO_ScreenCmd_t */
    if (strcmp(cmd, "HOME") == 0)    ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_HOME);
    else if (strcmp(cmd, "STUDY") == 0) ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_STUDY);
    else if (strcmp(cmd, "SLEEP") == 0) ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_SLEEP);
    else if (strcmp(cmd, "TIMER") == 0) ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_TIMER);
    else if (strcmp(cmd, "MORE") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_MORE);
    else if (strcmp(cmd, "TEMP") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_TEMP);
    else if (strcmp(cmd, "BRON") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_BRON);
    else if (strcmp(cmd, "BROF") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_BROF);
    else if (strcmp(cmd, "HLTH") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_HLTH);
    else if (strcmp(cmd, "PTON") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_PTON);
    else if (strcmp(cmd, "PTOF") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_PTOF);
    else if (strcmp(cmd, "FTON") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_FTON);
    else if (strcmp(cmd, "FTOF") == 0)  ASRPRO_ScreenCmd_Handler(ASRPRO_SCREEN_CMD_FTOF);
    /* 外设控制 */
    else if (strcmp(cmd, "BUZZER") == 0) {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, GPIO_PIN_SET);
        osDelay(200);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, GPIO_PIN_RESET);
        onenet_log("BUZZER triggered");
    }
    else if (strcmp(cmd, "WAKE") == 0) {
        g_low_power_active = 0;
        onenet_log("WAKE: low_power disabled");
    }
    /* TIME:2026,7,9,15,30,0,4 (年月日时分秒星期) */
    else if (strncmp(cmd, "TIME:", 5) == 0) {
        ESP_TimeInfo_t t = {0};
        if (sscanf(cmd+5, "%hu,%hhu,%hhu,%hhu,%hhu,%hhu,%hhu",
                   &t.year, &t.month, &t.day,
                   &t.hour, &t.minute, &t.second, &t.weekday) >= 6) {
            ESP_StoreTime(&t);
            onenet_log("TIME synced: %d/%d/%d %d:%02d:%02d",
                       t.year, t.month, t.day, t.hour, t.minute, t.second);
        }
    }
    /* WEATHER:25.6,65,晴,1013,05:30 (温度,湿度,描述,气压,日出) */
    else if (strncmp(cmd, "WEATHER:", 8) == 0) {
        ESP_WeatherInfo_t w = {0};
        char desc[32] = {0}, sunrise[8] = {0};
        int temp_int = 0;
        if (sscanf(cmd+8, "%d,%hhu,%31[^,],%hu,%7s",
                   &temp_int, &w.humidity, desc, &w.pressure, sunrise) >= 3) {
            w.temperature = (int16_t)(temp_int * 10);  /* °C → °C*10 */
            strncpy(w.description, desc, sizeof(w.description)-1);
            strncpy(w.sunrise, sunrise, sizeof(w.sunrise)-1);
            ESP_StoreWeather(&w);
            onenet_log("WEATHER synced: %d.%d°C, %d%%, %s",
                       w.temperature/10, w.temperature%10, w.humidity, w.description);
        }
    }
    /* SET:key:value 格式 (亮度/低功耗等参数设置) */
    else if (strncmp(cmd, "SET:", 4) == 0) {
        char key[32] = {0}, val[32] = {0};
        const char *k = cmd + 4, *sep = strchr(k, ':');
        if (sep) {
            uint16_t kl = (uint16_t)(sep - k);
            if (kl >= sizeof(key)) kl = sizeof(key) - 1;
            memcpy(key, k, kl);
            strncpy(val, sep + 1, sizeof(val) - 1);
            if (strcmp(key, "brightness") == 0) {
                uint8_t pct = (uint8_t)atoi(val);
                if (pct > 100) pct = 100;
                LCD_SetBrightness(pct);
                onenet_log("SET brightness=%d%%", pct);
            } else if (strcmp(key, "auto_brightness") == 0) {
                bh1750_auto_enabled = (strcmp(val, "1") == 0 || strcmp(val, "true") == 0) ? 1 : 0;
            } else if (strcmp(key, "low_power") == 0) {
                g_low_power_active = (strcmp(val, "1") == 0 || strcmp(val, "true") == 0) ? 1 : 0;
            }
        }
    }
    else {
        onenet_log("Unknown cmd: '%s'", cmd);
    }
}

/* ======================== 传感器 JSON 构建 ======================== */

uint16_t OneNet_BuildSensorJson(char *buf, uint16_t size)
{
    LD2410_Data_t *radar = LD2410_GetData();
    int pos = 0;
    double lux = BH1750_ReadLux();
    uint16_t mq4_raw = 0;

    if (adc1MutexHandle && osMutexAcquire(adc1MutexHandle, osWaitForever) == osOK)
    {
        HAL_ADC_Start(&hadc1);
        /* Scan mode: poll for 2 channels (CH18 + CH4), need only rank1 (CH18) */
        for (uint8_t i = 0; i < 2; i++)
        {
            if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK)
                { uint32_t v = HAL_ADC_GetValue(&hadc1); if (i == 0) mq4_raw = (uint16_t)v; }
        }
        HAL_ADC_Stop(&hadc1);
        osMutexRelease(adc1MutexHandle);
    }

    /* ── 全部字段, 传感器直接读取, 无数据时自然为0 ── */
    float t   = aht20_temperature;
    float h   = aht20_humidity;
    double lx = lux >= 0 ? lux : 0.0;
    int    ab = bh1750_auto_enabled;
    int    pp = radar->moving_target.target_exist;
    int    md = radar->moving_target.distance;
    int    me = radar->moving_target.energy;
    int    sd = radar->stationary_target.distance;
    int    se = radar->stationary_target.energy;
    int    ms = radar->motion_state;
    float  ap = ai_person_prob;
    int    ad = (ai_person_prob >= 0.6f) ? 1 : 0;
    int    ga = (int)(((uint32_t)mq4_raw * 4095) / 65535);
    float  gv = (mq4_raw * 3.3f) / 65536.0f;
    uint32_t up = (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ);
    int    lp = g_low_power_active;

    pos += snprintf(buf + pos, size - pos,
        "{"
        "\"id\":\"%lu\","
        "\"params\":{"
        "\"temperature\":{\"value\":%.1f},"
        "\"humidity\":{\"value\":%.1f},"
        "\"lux\":{\"value\":%.0f},"
        "\"auto_brightness\":{\"value\":%d},"
        "\"person_present\":{\"value\":%d},"
        "\"moving_distance\":{\"value\":%d},"
        "\"moving_energy\":{\"value\":%d},"
        "\"stationary_distance\":{\"value\":%d},"
        "\"stationary_energy\":{\"value\":%d},"
        "\"motion_state\":{\"value\":%d},"
        "\"ai_person_prob\":{\"value\":%.2f},"
        "\"ai_person_detected\":{\"value\":%d},"
        "\"gas_adc\":{\"value\":%d},"
        "\"gas_voltage\":{\"value\":%.3f},"
        "\"uptime\":{\"value\":%lu},"
        "\"low_power\":{\"value\":%d}",
        (uint32_t)xTaskGetTickCount(),
        t, h, lx, ab, pp, md, me, sd, se, ms, ap, ad, ga, gv, up, lp);
    pos += snprintf(buf + pos, size - pos,
        "},"
        "\"version\":\"1.0\""
        "}");
    return (uint16_t)pos;
}

/* ======================== 公开 API ======================== */

void OneNet_Init(OneNet_CmdCallback_t cmd_cb)
{
    g_cmd_cb = cmd_cb;
    g_state = ONENET_STATE_WIFI_WAIT;
    onenet_log("Module initialized (raw-TCP MQTT mode)");
}

OneNet_State_t OneNet_GetState(void)
{
    return g_state;
}

uint8_t OneNet_PublishNow(void)
{
    if (g_state != ONENET_STATE_RUNNING) return 1;

    char json_buf[ONENET_JSON_BUF_SIZE];
    memset(json_buf, 0, sizeof(json_buf));
    uint16_t json_len = OneNet_BuildSensorJson(json_buf, sizeof(json_buf));

    uint16_t pkt_len = mqtt_build_publish(ONENET_TOPIC_PROP_POST, json_buf);
    if (tcp_send(g_mqtt_buf, pkt_len) == ESP_OK) {
        g_last_pub_tick = xTaskGetTickCount();
        return 0;
    }
    return 1;
}

/* ======================== OneNET 主任务 ======================== */

/**
 * @brief  OneNET MQTT 主任务 — 裸 TCP + MQTT 状态机
 *
 *   状态转换:
 *     WIFI_WAIT ──(IP就绪)──→ TCP_CONNECTING
 *     TCP_CONNECTING ──(CONNECT)──→ MQTT_HANDSHAKE
 *     MQTT_HANDSHAKE ──(CONNACK OK)──→ MQTT_SUBSCRIBING
 *     MQTT_SUBSCRIBING ──(SUBACK OK)──→ RUNNING
 *     任何状态 ──(断开/超时)──→ DISCONNECTED ──→ WIFI_WAIT
 */
void OneNet_Task(void *argument)
{
    onenet_log("Task started");

    /* 低功耗: 等待 AI 检测到人后继续 */
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }

    /* 等待 ESP_Task 完成 WiFi 连接
     * 重要: 不能在此期间调用任何 ESP_SendCmd/ESP_WiFi_GetIP,
     *       因为会清空共享的 esp_response_buf, 导致 ESP_Task 的
     *       WiFi 连接响应丢失! 只能通过 ESP_DataStore 检查状态。 */
    onenet_log("Waiting for WiFi (managed by ESP_Task)...");
    while (1) {
        const ESP_DataStore_t *store = ESP_GetDataStore();
        if (strlen(store->ip) > 0 && strcmp(store->ip, "0.0.0.0") != 0) {
            onenet_log("WiFi ready, IP=%s", store->ip);
            break;
        }
        osDelay(3000);
    }

    /* 裸 TCP MQTT 模式 (ESP32 无 MQTT AT 指令) */

    g_state = ONENET_STATE_WIFI_WAIT;

    for (;;) {
        switch (g_state) {

        /* ===== TCP 连接 ===== */
        case ONENET_STATE_WIFI_WAIT:
        case ONENET_STATE_DISCONNECTED: {
            char ip[16];

            g_state = ONENET_STATE_TCP_CONNECTING;
            ip[0] = '\0';  /* 初始化移到这里, 避免编译器 warning #546 */
            g_packet_id = 1;

            /* 检查 WiFi 是否还在线 (通过 DataStore, 不发送AT命令) */
            {
                const ESP_DataStore_t *store = ESP_GetDataStore();
                if (strlen(store->ip) == 0 || strcmp(store->ip, "0.0.0.0") == 0) {
                    onenet_log("WiFi lost (IP=%s), waiting for ESP_Task...", store->ip);
                    while (1) {
                        store = ESP_GetDataStore();
                        if (strlen(store->ip) > 0 && strcmp(store->ip, "0.0.0.0") != 0) break;
                        osDelay(3000);
                    }
                    onenet_log("WiFi restored, IP=%s", store->ip);
                }
                strncpy(ip, store->ip, sizeof(ip) - 1);
                ip[sizeof(ip) - 1] = '\0';
            }

            /* 多Broker轮换 + 失败处理 */
            {
                static const char *hosts[] = { "mqttstls.heclouds.com", "183.230.40.39" };
                static uint8_t hidx = 0;
                uint8_t tcp_ok = (tcp_open(hosts[hidx], ONENET_BROKER_PORT) == ESP_OK);

                if (!tcp_ok) {
                    hidx = (hidx + 1) % 2;
                    g_fail_cnt++;
                    uint32_t delay;
                    if (g_fail_cnt <= 2)      delay = 100;
                    else if (g_fail_cnt == 3) delay = 5000;
                    else                      delay = 15000;
                    onenet_log("TCP fail #%d, retry %ds", g_fail_cnt, delay/1000);

                    if (g_fail_cnt >= 3) {
                        onenet_log("Too many failures, waiting for WiFi recovery...");
                        /* 不复位ESP32, 通过DataStore等待ESP_Task恢复WiFi */
                        while (1) {
                            const ESP_DataStore_t *store = ESP_GetDataStore();
                            if (strlen(store->ip) > 0 && strcmp(store->ip, "0.0.0.0") != 0) break;
                            osDelay(5000);
                        }
                        onenet_log("WiFi recovered");
                        g_fail_cnt = 0;
                    }
                    g_state = ONENET_STATE_DISCONNECTED;
                    osDelay(delay);
                    break;
                }
            }

            g_connected_since = 0;

            g_state = ONENET_STATE_MQTT_HANDSHAKE;
            /* fall through */
        }  /* end of WIFI_WAIT/DISCONNECTED case block */

        /* ===== MQTT CONNECT 握手 ===== */
        case ONENET_STATE_MQTT_HANDSHAKE: {
            /* 发送 CONNECT */
            uint16_t pkt_len = mqtt_build_connect();
            if (tcp_send(g_mqtt_buf, pkt_len) != ESP_OK) {
                onenet_log("CONNECT send failed");
                tcp_close();
                g_state = ONENET_STATE_DISCONNECTED;
                osDelay(ONENET_RECONNECT_DELAY_MS);
                break;
            }
            onenet_log("CONNECT sent (%d bytes)", pkt_len);

            /* 等待 CONNACK */
            int16_t rx_len = tcp_recv(g_tcp_rx_buf, sizeof(g_tcp_rx_buf), 10000);
            if (rx_len < 0) {
                onenet_log("TCP closed during CONNACK");
                tcp_close();
                g_state = ONENET_STATE_DISCONNECTED;
                osDelay(ONENET_RECONNECT_DELAY_MS);
                break;
            }
            if (rx_len == 0) {
                onenet_log("CONNACK timeout");
                tcp_close();
                g_state = ONENET_STATE_DISCONNECTED;
                osDelay(ONENET_RECONNECT_DELAY_MS);
                break;
            }

            if (mqtt_parse_connack(g_tcp_rx_buf, (uint16_t)rx_len) != 0) {
                onenet_log("CONNACK invalid");
                tcp_close();
                g_state = ONENET_STATE_DISCONNECTED;
                osDelay(ONENET_RECONNECT_DELAY_MS);
                break;
            }
            onenet_log("CONNACK OK");

            g_state = ONENET_STATE_MQTT_SUBSCRIBING;
            /* fall through */
        }

        /* ===== 订阅命令/属性设置 Topic ===== */
        case ONENET_STATE_MQTT_SUBSCRIBING: {
            uint16_t pkt_len = mqtt_build_subscribe(ONENET_TOPIC_PROP_SET);
            if (tcp_send(g_mqtt_buf, pkt_len) == ESP_OK) {
                onenet_log("SUBSCRIBE sent: %s", ONENET_TOPIC_PROP_SET);

                /* 等待 SUBACK (超时 5s, 失败不中断 — 订阅失败也能上报数据) */
                int16_t rx_len = tcp_recv(g_tcp_rx_buf, sizeof(g_tcp_rx_buf), 5000);
                if (rx_len > 0 && mqtt_parse_suback(g_tcp_rx_buf, (uint16_t)rx_len) == 0) {
                    onenet_log("SUBACK OK");
                } else {
                    onenet_log("SUBACK timeout/fail (will continue without cmd rx)");
                }
            } else {
                onenet_log("SUBSCRIBE send failed (continuing)");
            }

            /* 订阅属性上报应答 (消除 "subscription not exist" 警告) */
            {
                uint16_t pkt_len = mqtt_build_subscribe(ONENET_TOPIC_PROP_REPLY);
                if (tcp_send(g_mqtt_buf, pkt_len) == ESP_OK) {
                    onenet_log("SUBSCRIBE sent: %s", ONENET_TOPIC_PROP_REPLY);
                    int16_t rx_len = tcp_recv(g_tcp_rx_buf, sizeof(g_tcp_rx_buf), 3000);
                    if (rx_len > 0 && mqtt_parse_suback(g_tcp_rx_buf, (uint16_t)rx_len) == 0)
                        onenet_log("SUBACK OK");
                }
            }

            g_fail_cnt = 0;  /* 连接成功, 清零失败计数 */
            g_connected_since = xTaskGetTickCount();  /* 记录稳定连接开始时刻 */
            g_state = ONENET_STATE_RUNNING;
            g_last_pub_tick = xTaskGetTickCount();
            g_last_ping_tick = xTaskGetTickCount();

            /* 立即上报一次数据 */
            OneNet_PublishNow();
            break;
        }

        /* ===== 正常运行 ===== */
        case ONENET_STATE_RUNNING: {
            uint32_t now = xTaskGetTickCount();
            static uint8_t rx_err_cnt = 0;  /* 连续接收错误计数 */

            /* 1. 检查 TCP 数据 */
            int16_t rx_len = tcp_recv(g_tcp_rx_buf, sizeof(g_tcp_rx_buf), 10);
            if (rx_len < 0) {
                rx_err_cnt++;
                /* 连续3次错误才判定断开, 避免误判 */
                if (rx_err_cnt >= 3) {
                    onenet_log("TCP disconnected (3 consecutive errors)");
                    tcp_close();
                    rx_err_cnt = 0;
                    if (g_connected_since != 0) {
                        g_fail_cnt = 0;
                        g_connected_since = 0;
                    }
                    g_state = ONENET_STATE_DISCONNECTED;
                    break;
                }
                /* 单次错误不清除, 等待下次检查 */
            }
            if (rx_len > 0) {
                rx_err_cnt = 0;  /* 成功接收, 清零错误计数 */
                uint8_t pkt_type = g_tcp_rx_buf[0] & 0xF0;
                if (pkt_type == 0x30) {
                    mqtt_handle_rx_publish(g_tcp_rx_buf, (uint16_t)rx_len);
                } else if (g_tcp_rx_buf[0] == MQTT_PINGRESP) {
                } else if (g_tcp_rx_buf[0] == MQTT_PUBACK) {
                }
            }

            /* 2. 定时上报 */
            if ((now - g_last_pub_tick) >= ONENET_PUB_INTERVAL_MS) {
                if (OneNet_PublishNow() != 0) {
                    onenet_log("Publish failed, reconnecting...");
                    tcp_close();
                    ESP_StoreWiFiInfo("", NULL, 0);  /* 通知ESP_Task */
                    g_state = ONENET_STATE_DISCONNECTED;
                    break;
                }
            }

            /* 3. 心跳 (15s间隔, 快速发现断开) */
            if ((now - g_last_ping_tick) >= 15000) {
                uint16_t ping_len = mqtt_build_pingreq();
                if (tcp_send(g_mqtt_buf, ping_len) != ESP_OK) {
                    onenet_log("PING failed, reconnecting...");
                    tcp_close();
                    ESP_StoreWiFiInfo("", NULL, 0);  /* 通知ESP_Task */
                    g_state = ONENET_STATE_DISCONNECTED;
                    break;
                }
                g_last_ping_tick = now;
            }

            /* 4. 检查 WiFi (通过DataStore, 不发送AT命令) */
            {
                const char *cur_ip = ESP_GetDataStore()->ip;
                if (strlen(cur_ip) == 0 || strcmp(cur_ip, "0.0.0.0") == 0) {
                    onenet_log("WiFi lost!");
                    tcp_close();
                    g_state = ONENET_STATE_DISCONNECTED;
                    break;
                }
            }

            osDelay(50);
            break;
        }

        default:
            g_state = ONENET_STATE_DISCONNECTED;
            break;
        }
    }
}

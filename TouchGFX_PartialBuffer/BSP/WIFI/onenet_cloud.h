/**
 ******************************************************************************
 * @file    onenet_cloud.h
 * @brief   OneNET 云平台 MQTT 接入模块 (裸 TCP + MQTT 协议栈)
 * @note
 *   不依赖 ESP32 AT 固件的 MQTT 指令集，使用 AT+CIPSTART 建立 TCP 连接后
 *   手动构造 MQTT 二进制报文进行通信。兼容所有 ESP32 AT 固件版本。
 *
 *   OneNET MQTT 连接参数:
 *     Broker:  mqttstls.heclouds.com:1883
 *     Client:  ESP32C3
 *     User:    EQF7B42AP6
 *     Pass:    设备鉴权 Key
 *
 *   数据上报:  $sys/EQF7B42AP6/ESP32C3/dp/post/json
 *   命令订阅:  $sys/EQF7B42AP6/ESP32C3/cmd/request/+
 ******************************************************************************
 */

#ifndef __ONENET_CLOUD_H
#define __ONENET_CLOUD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "ESP32C3.h"
#include <stdint.h>

/* ======================== OneNET 平台配置 ======================== */

#define ONENET_PRODUCT_ID       "VdpP846Yj3"
#define ONENET_DEVICE_NAME      "STM32H743_ONE"
#define ONENET_DEVICE_KEY       "dVFMcnVBQzlvRFJRUjN3bloxbjNnamJZMWF1YjlEWVQ="

/* OneNET MQTT 密码: 设备级访问 Token */
#define ONENET_MQTT_PASSWORD    "version=2018-10-31&res=products%2FVdpP846Yj3%2Fdevices%2FSTM32H743_ONE&et=1846689361&method=md5&sign=ODST2OiWi%2B8g5zPUFsHH7w%3D%3D"

#define ONENET_BROKER_HOST      "mqttstls.heclouds.com"
#define ONENET_BROKER_PORT      8883  /* TLS端口, 不会被企业防火墙拦截 */

/* Topic 宏 — OneNET Studio / 物模型 格式 */
#define ONENET_TOPIC_PROP_POST  "$sys/" ONENET_PRODUCT_ID "/" ONENET_DEVICE_NAME "/thing/property/post"
#define ONENET_TOPIC_PROP_SET   "$sys/" ONENET_PRODUCT_ID "/" ONENET_DEVICE_NAME "/thing/property/set"
#define ONENET_TOPIC_PROP_REPLY "$sys/" ONENET_PRODUCT_ID "/" ONENET_DEVICE_NAME "/thing/property/post/reply"
#define ONENET_TOPIC_CMD_REQ    "$sys/" ONENET_PRODUCT_ID "/" ONENET_DEVICE_NAME "/thing/service/+/invoke"

/* 运行参数 */
#define ONENET_PUB_INTERVAL_MS      5000
#define ONENET_KEEPALIVE_SEC        60
#define ONENET_RECONNECT_DELAY_MS   5000
#define ONENET_CMD_BUF_SIZE         256
#define ONENET_JSON_BUF_SIZE        1024
#define ONENET_TCP_RX_BUF_SIZE      1024
#define ONENET_MQTT_PKT_MAX         2048

/* ======================== 状态定义 ======================== */

typedef enum {
    ONENET_STATE_WIFI_WAIT = 0,
    ONENET_STATE_TCP_CONNECTING,
    ONENET_STATE_MQTT_HANDSHAKE,
    ONENET_STATE_MQTT_SUBSCRIBING,
    ONENET_STATE_RUNNING,
    ONENET_STATE_DISCONNECTED
} OneNet_State_t;

/* ======================== 命令回调 ======================== */

typedef uint8_t (*OneNet_CmdCallback_t)(const char *cmd, const char *cmdid);

/* ======================== 任务句柄 ======================== */

extern osThreadId_t onenetTaskHandle;
extern const osThreadAttr_t onenetTask_attributes;

/* ======================== API ======================== */

void          OneNet_Init(OneNet_CmdCallback_t cmd_cb);
void          OneNet_Task(void *argument);
OneNet_State_t OneNet_GetState(void);
uint8_t       OneNet_PublishNow(void);
uint16_t      OneNet_BuildSensorJson(char *buf, uint16_t size);

#ifdef __cplusplus
}
#endif

#endif /* __ONENET_CLOUD_H */

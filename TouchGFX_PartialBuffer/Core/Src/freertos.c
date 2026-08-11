/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "./BSP/ASRPRO/ASRPRO.h"  /* 天问ASRPRO语音模块驱动 */
#include "./BSP/WIFI/ESP32C3.h"  /* ESP32C3 WiFi模块驱动 */
#include "./BSP/BH1750/BH1750.h"  /* BH1750环境光传感器驱动 */
#include "./BSP/AHT20/AHT20.h"  /* AHT20温湿度传感器驱动 */
#include "./BSP/LD2410/ld2410.h"  /* LD2410毫米波雷达驱动 */
#include "./BSP/OpenMV/openmv.h"  /* OpenMV摄像头通信模块 */
#include "./BSP/USART/USART_Test.h"  /* 调试串口 uart_send */
// #include "./BSP/WIFI/esp32_http_server.h"  /* ESP32 HTTP Server - 暂不使用 */
#include "./BSP/WIFI/onenet_cloud.h"  /* OneNET 云平台 MQTT 模块 */
#include "app_x-cube-ai.h"  /* X-CUBE-AI 人体检测推理 */
#include "./BSP/Battery/bsp_battery.h"  /* 电池电压检测 (PC4/ADC1) */
#include "./BSP/MQ4/mq4.h"              /* MQ-4 甲烷传感器 (PA4/ADC1) */
#include "./BSP/Motor/motor.h"           /* 振动马达 (PA3/TIM5_CH4) */
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* 低功耗控制: 0=正常运行, 1=仅LD2410+AI运行 */
volatile uint8_t g_low_power_active = 1;  /* 启动时进入低功耗, AI检测到人后唤醒 */
/* USER CODE END Variables */
/* Definitions for ESP32C3 */
osMessageQueueId_t espRxQueueHandle;   /* UART RX 字节队列 */
osMutexId_t        espTxMutexHandle;   /* ESP32C3 TX 互斥锁 */
osMutexId_t        uartTxMutexHandle;  /* USART1 TX 互斥锁 */
osMutexId_t        adc1MutexHandle;    /* ADC1 互斥锁 */
/* Definitions for touchGFX */
osThreadId_t touchGFXHandle;
const osThreadAttr_t touchGFX_attributes = {
  .name = "touchGFX",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for ESP32C3 */
osThreadId_t espRxTaskHandle;
const osThreadAttr_t espRxTask_attributes = {
  .name = "espRx",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
osThreadId_t espTaskHandle;
const osThreadAttr_t espTask_attributes = {
  .name = "espTask",
  .stack_size = 4096 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for ASRPRO */
osThreadId_t asrproTaskHandle;
const osThreadAttr_t asrproTask_attributes = {
  .name = "asrpro",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for BH1750 light sensor + backlight PWM */
osThreadId_t bh1750TaskHandle;
const osThreadAttr_t bh1750Task_attributes = {
  .name = "bh1750",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
osThreadId_t backlightTaskHandle;
const osThreadAttr_t backlightTask_attributes = {
  .name = "backlight",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for AHT20 temperature/humidity sensor */
osThreadId_t aht20TaskHandle;
const osThreadAttr_t aht20Task_attributes = {
  .name = "aht20",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for LD2410 radar task */
osThreadId_t ld2410TaskHandle;
const osThreadAttr_t ld2410Task_attributes = {
  .name = "ld2410Task",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for Supervisor task (LD2410 + AI + OpenMV) */
osThreadId_t supervisorTaskHandle;
const osThreadAttr_t supervisorTask_attributes = {
  .name = "supervisorTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for Battery monitor task */
osThreadId_t batteryTaskHandle;
const osThreadAttr_t batteryTask_attributes = {
  .name = "batteryTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Definitions for MQ-4 gas sensor task */
osThreadId_t mq4TaskHandle;
const osThreadAttr_t mq4Task_attributes = {
  .name = "mq4Task",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
void ESP_Task(void *argument);
void ASRPRO_Task(void *argument);
void SupervisorTask(void *argument);
// void HTTP_Server_Task(void *argument);  /* 暂不使用 */
void OneNet_Task(void *argument);
/* USER CODE END FunctionPrototypes */

void TouchGFX_Task(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  const osMutexAttr_t espTxMutex_attr = { .name = "espTxMutex" };
  espTxMutexHandle = osMutexNew(&espTxMutex_attr);
  const osMutexAttr_t uartTxMutex_attr = { .name = "uartTxMutex" };
  uartTxMutexHandle = osMutexNew(&uartTxMutex_attr);
  const osMutexAttr_t adc1Mutex_attr = { .name = "adc1Mutex" };
  adc1MutexHandle = osMutexNew(&adc1Mutex_attr);
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  const osMessageQueueAttr_t espRxQueue_attr = { .name = "espRxQueue" };
  espRxQueueHandle = osMessageQueueNew(256, 1, &espRxQueue_attr);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of touchGFX */
  touchGFXHandle = osThreadNew(TouchGFX_Task, NULL, &touchGFX_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  espRxTaskHandle = osThreadNew(ESP_RxTask, NULL, &espRxTask_attributes);
  espTaskHandle  = osThreadNew(ESP_Task,  NULL, &espTask_attributes);
  asrproTaskHandle = osThreadNew(ASRPRO_Task, NULL, &asrproTask_attributes);
  /* BH1750 环境光传感器 + 背光 PWM */
  bh1750TaskHandle = osThreadNew(StartBH1750Task, NULL, &bh1750Task_attributes);
  backlightTaskHandle = osThreadNew(StartBacklightPWMTask, NULL, &backlightTask_attributes);
  aht20TaskHandle = osThreadNew(StartAHT20Task, NULL, &aht20Task_attributes);
  ld2410TaskHandle = osThreadNew(LD2410_ProcessTask, NULL, &ld2410Task_attributes);
  supervisorTaskHandle = osThreadNew(SupervisorTask, NULL, &supervisorTask_attributes);
  onenetTaskHandle = osThreadNew(OneNet_Task, NULL, &onenetTask_attributes);  /* OneNET MQTT 云连接 */
  batteryTaskHandle = osThreadNew(StartBatteryTask, NULL, &batteryTask_attributes);  /* 电池电压检测 */
  mq4TaskHandle     = osThreadNew(StartMQ4Task,     NULL, &mq4Task_attributes);      /* MQ-4 甲烷检测 */
  /* HTTP Server 暂不使用 */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);  /* 默认背光全亮 */

  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_TouchGFX_Task */
/**
  * @brief  Function implementing the touchGFX thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_TouchGFX_Task */
__weak void TouchGFX_Task(void *argument)
{
  /* USER CODE BEGIN TouchGFX_Task */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END TouchGFX_Task */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
  * @brief  ESP32C3 管理任务
  *         初始化 ESP32、连接 WiFi、定期通过 SNTP 同步网络时间
  *         时间数据存储在 ESP_DataStore_t 中，TouchGFX Model 通过 ESP_GetDataStore() 读取
  */
void ESP_Task(void *argument)
{
    /* 低功耗: 等待 AI 检测到人后继续 */
    while (g_low_power_active) { osDelay(1000); }

    extern UART_HandleTypeDef huart1;
    #define ESP_LOG(s) HAL_UART_Transmit(&huart1, (uint8_t*)(s), sizeof(s)-1, 200)

    ESP_LOG("[ESP] Task entered!\r\n");

    ESP_TimeInfo_t time_info;
    uint8_t test_ok = 0;

    /* 初始化 ESP32C3 驱动 */
    ESP_Init();
    ESP_LOG("[ESP] Init done\r\n");

    /* 等待模块启动 */
    osDelay(3000);
    ESP_LOG("[ESP] Reset...\r\n");

    /* 复位 ESP32 */
    ESP_Reset();
    osDelay(1000);  /* 等待ESP32启动稳定 (参考WIFI_BLUE项目) */

    /* 测试 AT（带重试） */
    for (uint8_t retry = 0; retry < 10; retry++)
    {
        ESP_LOG("[ESP] AT test...\r\n");
        if (ESP_TestAT() == ESP_OK)
        {
            test_ok = 1;
            break;
        }
        osDelay(2000);
        ESP_Reset();
    }

    if (!test_ok)
    {
        ESP_LOG("[ESP] AT FAIL\r\n");
        for (;;) { osDelay(1000); }
    }

    ESP_LOG("[ESP] AT OK\r\n");

    /* AT 通信正常，继续初始化 */
    ESP_EchoOff();
    ESP_WiFi_SetMode(ESP_WIFI_MODE_STA);

    /* 连接 WiFi */
    ESP_LOG("[ESP] Connecting WiFi...\r\n");
    while (ESP_WiFi_Connect(WIFI_SSID, WIFI_PASSWORD) != ESP_OK)
    {
        /* 打印ESP32的实际响应，用于诊断WiFi连接失败原因 */
        const char *resp = ESP_GetResponse();
        uint16_t rlen = strlen(resp);
        if (rlen > 0) {
            char dbg_hdr[32];
            int n = snprintf(dbg_hdr, sizeof(dbg_hdr), "[ESP] resp[%d]: ", rlen);
            HAL_UART_Transmit(&huart1, (uint8_t*)dbg_hdr, n, 100);
            HAL_UART_Transmit(&huart1, (uint8_t*)resp, rlen > 128 ? 128 : rlen, 500);
            HAL_UART_Transmit(&huart1, (uint8_t*)"\r\n", 2, 100);
        } else {
            ESP_LOG("[ESP] resp: (empty)\r\n");
        }
        osDelay(5000);
    }
    ESP_LOG("[ESP] WiFi OK\r\n");

    /* 获取并存储 IP (OneNET/HTTP Server 依赖此数据) */
    {
        char ip[16] = {0};
        if (ESP_WiFi_GetIP(ip) == ESP_OK && strlen(ip) > 0) {
            ESP_StoreWiFiInfo(ip, WIFI_SSID, 0);
            extern UART_HandleTypeDef huart1;
            char dbg[48];
            int n = snprintf(dbg, sizeof(dbg), "[ESP] IP=%s\r\n", ip);
            HAL_UART_Transmit(&huart1, (uint8_t*)dbg, n, 200);
        } else {
            ESP_LOG("[ESP] GetIP failed!\r\n");
        }
    }

    /* SNTP 时间同步 — 暂时禁用，优先调试 OneNET MQTT 连接 */
    /*
    if (ESP_HTTP_GetTime(&time_info) == ESP_OK)
    {
        ESP_StoreTime(&time_info);
    }
    */

    /* 天气数据获取 — 暂时禁用 */
    /*
    {
        ESP_WeatherInfo_t weather_info;
        if (ESP_HTTP_GetWeather(&weather_info, "beijing") == ESP_OK)
        {
            ESP_StoreWeather(&weather_info);
        }
    }
    */

    /* 主循环：通过 DataStore 监控 WiFi，不发送AT命令
     * 原因: 发送 AT+CWSTATE 会清空 esp_response_buf，导致 OneNet_Task
     *       正在接收的 MQTT TCP 数据丢失，引起 MQTT 频繁断连。
     *       OneNet_Task 检测到 TCP 断开会清除 ip，此处检测到后重连 WiFi。 */
    for (;;)
    {
        osDelay(10 * 1000);

        const char *ip = ESP_GetDataStore()->ip;
        if (strlen(ip) == 0 || strcmp(ip, "0.0.0.0") == 0) {
            ESP_LOG("[ESP] WiFi lost, reconnecting...\r\n");
            ESP_WiFi_Connect(WIFI_SSID, WIFI_PASSWORD);
            char new_ip[16] = {0};
            if (ESP_WiFi_GetIP(new_ip) == ESP_OK && strlen(new_ip) > 0 && strcmp(new_ip, "0.0.0.0") != 0) {
                ESP_StoreWiFiInfo(new_ip, WIFI_SSID, 0);
                ESP_LOG("[ESP] WiFi restored\r\n");
            }
        }
    }

    // #undef ESP_LOG
}

/**
  * @brief  ASRPRO语音模块任务
  *         周期性调用ASRPRO_Process()处理串口数据
  *         当识别到屏幕导航语音命令时, 通过回调触发TouchGFX界面切换
  */
void ASRPRO_Task(void *argument)
{
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }

    // extern UART_HandleTypeDef huart1;
    // #define ASR_LOG(s) HAL_UART_Transmit(&huart1, (uint8_t*)(s), sizeof(s)-1, 200)

    // ASR_LOG("[ASR] Task start\r\n");

    /* 注册屏幕命令回调 (定义在 FrontendApplication.cpp) */
    extern void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd);
    ASRPRO_RegisterScreenCmdCallback(ASRPRO_ScreenCmd_Handler);
    // ASR_LOG("[ASR] CB reg ok\r\n");

    /* 启动USART3接收 */
    ASRPRO_StartReceive();
    // ASR_LOG("[ASR] RX start ok\r\n");

    /* 主循环: 每20ms处理一次串口数据 */
    for (;;)
    {
        // if (asrpro_rx_flag == ASRPRO_RX_COMPLETE)
        // {
        //     ASR_LOG("[ASR] RX len=");
        //     char len_c = '0' + asrpro_rx_len;
        //     HAL_UART_Transmit(&huart1, (uint8_t*)&len_c, 1, 200);
        //     ASR_LOG("\r\n");
        // }
        ASRPRO_Process();
        osDelay(20);
    }

    // #undef ASR_LOG
}

/**
  * @brief  Supervisor task - reads LD2410 radar, runs AI inference, controls OpenMV
  * @param  argument: Not used
  * @retval None
  * @note   LD2410_ProcessTask handles LD2410 data acquisition and processing.
  *         This task only reads the processed data and runs AI inference.
  */
void SupervisorTask(void *argument)
{
    extern UART_HandleTypeDef huart1;
    extern UART_HandleTypeDef huart7;

    /* Initialize OpenMV on UART7 */
    OpenMV_Init(&huart7);

    uint8_t openmv_running = 0;
    uint8_t prev_person = 0;
    uint8_t fatigue_on = 0;
    uint8_t posture_on = 0;
    const float AI_THRESHOLD = 0.85f;
    uint8_t person_detect_count = 0;
    const uint8_t PERSON_WAKE_COUNT = 3;

    /* 休眠: 识别率 < 0.85 进入低功耗, ≥ 0.85 唤醒
       衰减计数: <阈值 +2, ≥阈值 -1, 避免单次噪声尖峰清零累积 */
    const float AI_SLEEP_THRESHOLD = 0.82f;
    const uint8_t SLEEP_TRIGGER = 6;        /* 计数达此值 (约 10s) 触发休眠 */
    uint8_t sleep_count = 0;

    /* 低功耗启动: 关背光 */
    HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);

    for (;;)
    {
        /* 0. Forward UART7 (OpenMV) data to USART1 */
        // {
        //     OpenMV_RxBuffer_t *rx = OpenMV_GetRxBuffer();
        //     while (rx->head != rx->tail)
        //     {
        //         uint8_t ch = rx->data[rx->tail];
        //         rx->tail = (rx->tail + 1) % OPENMV_RX_BUF_SIZE;
        //         HAL_UART_Transmit(&huart1, &ch, 1, 10);
        //     }
        // }

        /* 1. Run AI inference on radar data */
        acquire_and_process_data((ai_i8**)data_ins);
        ai_run();
        post_process((ai_i8**)data_outs);

        /* 2. Read radar state */
        LD2410_Data_t *data = LD2410_GetData();
        uint8_t person = (ai_person_prob >= AI_THRESHOLD) ? 1 : 0;

        /* ---- 低功耗状态机: 唤醒 / 休眠 ---- */
        if (g_low_power_active)
        {
            /* ====== 低功耗模式: 仅 AI+雷达运行, 等待唤醒 ====== */
            if (ai_person_prob >= AI_THRESHOLD)
            {
                person_detect_count++;
                if (person_detect_count >= PERSON_WAKE_COUNT)
                {
                    g_low_power_active = 0;
                    person_detect_count = 0;
                    sleep_count = 0;
                    HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);
                    OpenMV_Start();  /* 唤醒 OpenMV 摄像头 */
                    uart_send("[LP] Wake up! prob=%.2f >= %.2f\r\n",
                              ai_person_prob, AI_THRESHOLD);
                }
            }
            else
            {
                person_detect_count = 0;
            }
            osDelay(500);
            continue;
        }

        /* ====== 正常运行模式: 检测是否应进入低功耗 ====== */
        if (ai_person_prob < AI_SLEEP_THRESHOLD)
        {
            if (sleep_count < 200)
                sleep_count += 2;          /* 低于阈值: 快速累加 */
        }
        else if (sleep_count > 0)
        {
            sleep_count -= 1;              /* 高于阈值: 缓慢衰减 */
        }

        if (sleep_count >= SLEEP_TRIGGER)
        {
            /* 停止 OpenMV, 摄像头休眠 */
            OpenMV_Stop();
            fatigue_on = 0;
            posture_on = 0;
            /* 关背光 + 进入低功耗 */
            HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);
            g_low_power_active = 1;
            sleep_count = 0;
            person_detect_count = 0;
            uart_send("[LP] Sleep! prob=%.2f < %.2f\r\n",
                      ai_person_prob, AI_SLEEP_THRESHOLD);
            osDelay(500);
            continue;
        }

        /* 调试: 每 2s 打印一次, 观察 sleep_count 是否在累加 */
        {
            static uint32_t dbg_tick = 0;
            dbg_tick++;
            if (dbg_tick >= 4)  /* 500ms * 4 = 2s */
            {
                dbg_tick = 0;
                uart_send("[DBG] prob=%.2f sleep_cnt=%u/%u\r\n",
                          ai_person_prob, sleep_count, SLEEP_TRIGGER);
            }
        }

        /* 3. OpenMV 由 Screen3 手动控制, 不自动切换 */
        prev_person = person;

        /* 3b. Manual control via USART1 terminal */
        {
            uint8_t ch;
            if (HAL_UART_Receive(&huart1, &ch, 1, 1) == HAL_OK)
            {
                if ((ch == 'f' || ch == 'F') && !fatigue_on)
                {
                    fatigue_on = 1;
                    OpenMV_FatigueOn();
                    // uart_send("[CMD] Fatigue ON\r\n");
                }
                else if ((ch == 'o' || ch == 'O') && fatigue_on)
                {
                    fatigue_on = 0;
                    OpenMV_TrackMode();
                    // uart_send("[CMD] Fatigue OFF\r\n");
                }
                else if ((ch == 'p' || ch == 'P') && !posture_on)
                {
                    posture_on = 1;
                    OpenMV_PostureOn();
                    // uart_send("[CMD] Posture ON\r\n");
                }
                else if ((ch == 'q' || ch == 'Q') && posture_on)
                {
                    posture_on = 0;
                    OpenMV_TrackMode();
                    // uart_send("[CMD] Posture OFF\r\n");
                }
            }
        }

        /* 3c. OpenMV 模式由 Screen3 手动控制, 不自动重发 */

        /* 4. Status print every 2 seconds */
        {
            static uint32_t tick = 0;
            tick++;
            if (tick >= 4)  /* 500ms * 4 = 2s */
            {
                tick = 0;
                // uart_send("[AI] prob=%.2f person=%d | LD2410 dist=%d/%d io=%d\r\n",
                //           ai_person_prob, person,
                //           data->moving_target.distance,
                //           data->stationary_target.distance,
                //           HAL_GPIO_ReadPin(LD2410_IO_GPIO_Port, LD2410_IO_Pin));
            }
        }

        osDelay(500);
    }
}

/* USER CODE END Application */


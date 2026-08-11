/**
  ******************************************************************************
  * @file    mq4.c
  * @brief   MQ-4 methane sensor driver (PA4 / ADC1_INP18)
  *
  * @note    ADC1 扫描模式同时采集 CH18(MQ-4/PA4) + CH4(电池/PC4)
  *          ADC_ReadMQ4() 返回 Rank1 的值
  *
  *          转换流程: ADC_raw → V_out → Rs → Rs/R0 → ppm
  ******************************************************************************
  */
#include "./BSP/MQ4/mq4.h"
#include "adc.h"
#include "./BSP/USART/USART_Test.h"
#include <math.h>

/* ============================================================================
 *  全局变量
 * ============================================================================ */

volatile uint16_t g_mq4_ppm     = 0;
volatile float    g_mq4_voltage = 0.0f;

static MQ4_Info_t g_mq4_info = {0};

/* ============================================================================
 *  内部辅助函数
 * ============================================================================ */

/**
  * @brief  ADC 原始值 → 引脚电压
  */
static float adc_to_voltage(uint16_t raw)
{
    return ((float)raw / MQ4_ADC_RESOLUTION) * MQ4_ADC_VREF;
}

/**
  * @brief  电压 → 传感器电阻 Rs (kΩ)
  * @note   V_out = VCC * RL / (Rs + RL)
  *         → Rs = RL * (VCC - V_out) / V_out
  */
static float voltage_to_rs(float v_out)
{
    if (v_out >= (MQ4_VCC - 0.001f)) return 999.0f;   /* 防止除零 (VCC - v_out → 0) */
    return MQ4_RL_KOHM * v_out / (MQ4_VCC - v_out);
}

/**
  * @brief  Rs/R0 比值 → ppm
  * @note   用 gas = 1 - Rs/R0 作为气体浓度指标
  *         gas=0(Rs=R0) → 0ppm  洁净空气
  *         gas=0.55(ratio=0.45) → 约1000ppm
  *         gas=0.82(ratio=0.18) → 约5000ppm
  */
static uint16_t ratio_to_ppm(float ratio)
{
    if (ratio >= 1.0f)
        return 0;   /* 洁净空气或更干净 */

    float gas = 1.0f - ratio;   /* 0=洁净, 1=饱和 */

    /* ppm = k * gas^n, 拟合 MQ-4 数据手册曲线 */
    float ppm = 11070.0f * powf(gas, 4.02f);

    if (ppm < 0.0f)   ppm = 0.0f;
    if (ppm > (float)MQ4_MAX_PPM) ppm = (float)MQ4_MAX_PPM;

    return (uint16_t)ppm;
}

/* ============================================================================
 *  公共接口
 * ============================================================================ */

/**
  * @brief  读取 MQ-4 传感器信息 (执行一次 ADC 采样)
  */
MQ4_Info_t MQ4_Read(void)
{
    MQ4_Info_t info;
    uint32_t adc_val;

    adc_val = ADC_ReadMQ4();

    info.adc_raw   = (uint16_t)adc_val;
    info.voltage   = adc_to_voltage((uint16_t)adc_val);
    info.rs_kohm   = voltage_to_rs(info.voltage);
    info.ratio     = info.rs_kohm / MQ4_R0_KOHM;
    info.ppm       = ratio_to_ppm(info.ratio);

    /* 更新全局缓存 */
    g_mq4_info    = info;
    g_mq4_ppm     = info.ppm;
    g_mq4_voltage = info.voltage;

    return info;
}

/**
  * @brief  获取 MQ-4 ppm 值
  */
uint16_t MQ4_GetPPM(void)
{
    MQ4_Info_t info = MQ4_Read();
    return info.ppm;
}

/* ============================================================================
 *  FreeRTOS 任务
 * ============================================================================ */

void StartMQ4Task(void *argument)
{
    (void)argument;
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }

    MQ4_Info_t info;

    /* 诊断: 先发送启动消息, 确认任务存活 */
    // uart_send("[MQ4] Task started\r\n");

    /* 启动时采样一次 */
    info = MQ4_Read();
    // uart_send("[MQ4] %.2fV Rs=%.1fk Rs/R0=%.3f %uppm\r\n",
              // info.voltage, info.rs_kohm, info.ratio, info.ppm);

    for (;;)
    {
        info = MQ4_Read();

        // uart_send("[MQ4] %.2fV Rs=%.1fk Rs/R0=%.3f %uppm\r\n",
        //           info.voltage, info.rs_kohm, info.ratio, info.ppm);

        /* 蜂鸣器报警: ppm > 3000 时鸣叫 (PA2=TIM2_CH3 PWM) */
        if (info.ppm > 3000)
        {
            extern TIM_HandleTypeDef htim2;
            /* ppm 越高周期越短: 3000→500ms, 9999→150ms */
            uint32_t period = 650 - (info.ppm - 3000) / 20;
            if (period < 100) period = 100;

            HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_3);
            osDelay(period / 2);
            HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_3);
            osDelay(period / 2);
        }
        else
        {
            extern TIM_HandleTypeDef htim2;
            HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_3);
            osDelay(MQ4_SAMPLE_INTERVAL_MS);
        }
    }
}

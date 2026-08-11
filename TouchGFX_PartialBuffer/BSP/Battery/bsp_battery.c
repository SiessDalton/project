/**
  ******************************************************************************
  * @file    bsp_battery.c
  * @brief   Battery voltage measurement via ADC (PC4 / ADC1_INP4)
  *
  * @note    电池电压通过外部分压电阻 → PC4 → ADC1_INP4 采样
  *          采用扫描模式, ADC1 同时采集 CH18(PA4/MQ-4) 和 CH4(PC4/BAT)
  ******************************************************************************
  */
#include "./BSP/Battery/bsp_battery.h"
#include "adc.h"
#include "./BSP/USART/USART_Test.h"

/* ============================================================================
 *  全局变量 (供 TouchGFX Model / 其他模块读取)
 * ============================================================================ */

volatile uint8_t  g_battery_percentage = 0;
volatile float     g_battery_voltage    = 0.0f;

static BatteryInfo_t g_battery_info = {0};

/* 电压 EMA 滤波: 平滑 ADC 噪声, 快速响应真实电压变化 */
#define BAT_EMA_ALPHA  0.15f        /* 滤波系数 (越小越平滑, 0.15≈7次采样收敛) */
static float g_battery_voltage_filtered = 0.0f;
static uint8_t g_battery_filter_init = 0;  /* 首次采样直接赋值 */

/* ============================================================================
 *  内部辅助函数
 * ============================================================================ */

/**
  * @brief  ADC 原始值转换为电池电压
  * @param  adc_raw: ADC 16-bit 原始值
  * @retval 电池实际电压 (V)
  */
static float adc_to_battery_voltage(uint16_t adc_raw)
{
    float v_adc;
    float v_bat;

    /* Step 1: ADC 值 → 引脚电压 */
    v_adc = ((float)adc_raw / BAT_ADC_RESOLUTION) * BAT_ADC_VREF;

    /* Step 2: 引脚电压 → 电池实际电压 (补偿分压比) */
    v_bat = v_adc / BAT_VOLTAGE_DIVIDER;

    return v_bat;
}

/**
  * @brief  电池电压 → 电量百分比 (分段线性映射)
  * @param  voltage: 电池实际电压 (V)
  * @retval 电量百分比 (0~100)
  *
  * @note   LiPo 锂电池放电曲线简化模型:
  *         4.20V = 100%  (充满)
  *         3.70V = 50%   (标称)
  *         3.30V = 0%    (截止)
  *
  *         分段插值确保电量指示平滑:
  *           >4.20V → 100%
  *         4.20~3.70V → 100% ~ 50%  (线性)
  *         3.70~3.30V →  50% ~  0%  (线性)
  *           <3.30V →   0%
  */
static uint8_t voltage_to_percentage(float voltage)
{
    if (voltage >= BAT_FULL_VOLTAGE)
        return 100;

    if (voltage <= BAT_CUTOFF_VOLTAGE)
        return 0;

    /* 高段: 3.20V ~ 2.70V → 100% ~ 50% */
    if (voltage >= BAT_NOMINAL_VOLTAGE)
    {
        return 100 - (uint8_t)((BAT_FULL_VOLTAGE - voltage) /
                (BAT_FULL_VOLTAGE - BAT_NOMINAL_VOLTAGE) * 50.0f);
    }

    /* 低段: 2.70V ~ 2.25V → 50% ~ 0% */
    return (uint8_t)((voltage - BAT_CUTOFF_VOLTAGE) /
            (BAT_NOMINAL_VOLTAGE - BAT_CUTOFF_VOLTAGE) * 50.0f);
}

/* ============================================================================
 *  公共接口
 * ============================================================================ */

/**
  * @brief  读取电池电量信息 (执行一次 ADC 采样)
  */
BatteryInfo_t Battery_Read(void)
{
    BatteryInfo_t info;
    uint32_t adc_val;

    /* 读取电池 ADC 通道 (ADC1 CH4, PC4) */
    adc_val = ADC_ReadBattery();

    info.adc_raw     = (uint16_t)adc_val;
    info.voltage_adc = ((float)adc_val / BAT_ADC_RESOLUTION) * BAT_ADC_VREF;
    info.voltage_bat = adc_to_battery_voltage((uint16_t)adc_val);

    /* EMA 滤波: 平滑 ADC 采样噪声, 减少电量显示浮动 */
    if (!g_battery_filter_init)
    {
        g_battery_voltage_filtered = info.voltage_bat;
        g_battery_filter_init = 1;
    }
    else
    {
        g_battery_voltage_filtered += BAT_EMA_ALPHA *
            (info.voltage_bat - g_battery_voltage_filtered);
    }

    /* 用滤波后的电压计算百分比 */
    info.percentage = voltage_to_percentage(g_battery_voltage_filtered);

    /* 更新全局缓存 */
    g_battery_info = info;

    /* 更新全局变量 (供 TouchGFX Model 等模块读取) */
    g_battery_percentage = info.percentage;
    g_battery_voltage    = g_battery_voltage_filtered;

    return info;
}

/**
  * @brief  获取电池电量百分比 (0~100)
  */
uint8_t Battery_GetPercentage(void)
{
    BatteryInfo_t info = Battery_Read();
    return info.percentage;
}

/**
  * @brief  获取电池电压 (V)
  */
float Battery_GetVoltage(void)
{
    BatteryInfo_t info = Battery_Read();
    return info.voltage_bat;
}

/**
  * @brief  获取最新电池信息 (不触发新采样)
  */
BatteryInfo_t Battery_GetInfo(void)
{
    return g_battery_info;
}

/* ============================================================================
 *  FreeRTOS 电池监控任务
 * ============================================================================ */

/**
  * @brief  周期性电池监控任务
  * @note   每 BAT_SAMPLE_INTERVAL_MS 毫秒采样一次, 通过调试串口输出
  */
void StartBatteryTask(void *argument)
{
    (void)argument;
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }

    BatteryInfo_t info;

    /* 诊断: 先输出一条不带 ADC 的消息, 确认任务已启动 */
    // uart_send("[BAT] Task started\r\n");

    /* 启动时立即采样一次, 初始化全局缓存 */
    info = Battery_Read();
    // uart_send("[BAT] %.2fV %u%%\r\n",
              // info.voltage_bat,
              // info.percentage);

    for (;;)
    {
        info = Battery_Read();

        // uart_send("[BAT] %.2fV %u%%\r\n",
        //           info.voltage_bat,
        //           info.percentage);

        osDelay(BAT_SAMPLE_INTERVAL_MS);
    }
}

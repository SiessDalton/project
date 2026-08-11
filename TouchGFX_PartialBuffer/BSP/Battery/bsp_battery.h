/**
  ******************************************************************************
  * @file    bsp_battery.h
  * @brief   Battery voltage measurement via ADC (PC4 / ADC1_INP4)
  *
  * @note    Hardware: Battery voltage → external voltage divider → PC4 → ADC1_INP4
  *          Battery type: LiPo (3.7V nominal, 4.2V full, 3.3V cut-off assumed)
  ******************************************************************************
  */
#ifndef __BSP_BATTERY_H
#define __BSP_BATTERY_H

#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 *  硬件参数配置 (根据实际电路修改)
 * ============================================================================ */

/* ADC 参考电压 (V) */
#define BAT_ADC_VREF           3.30f

/* ADC 分辨率 (16-bit = 65536) */
#define BAT_ADC_RESOLUTION     65536.0f

/* 电压分压比: R_BOTTOM / (R_TOP + R_BOTTOM)
 * 例: 电池 → R_TOP(10k) → PC4 → R_BOTTOM(10k) → GND
 *     分压比 = 10k / (10k + 10k) = 0.5
 *     V_ADC = V_BAT * 分压比 → V_BAT = V_ADC / 分压比
 */
#define BAT_VOLTAGE_DIVIDER    1.0f   /* 电池电压 1.75~2.5V < 3.3V VREF, 无需分压 */

/* 电池类型参数
 * 充满电压 (V) — 对应 100% 电量 */
#define BAT_FULL_VOLTAGE       2.60f

/* 标称电压 (V) — 对应 ~50% 电量 */
#define BAT_NOMINAL_VOLTAGE    2.30f

/* 截止电压 (V) — 对应 0% 电量 */
#define BAT_CUTOFF_VOLTAGE     2.00f

/* 电池采样周期 (ms) */
#define BAT_SAMPLE_INTERVAL_MS 2000

/* ============================================================================
 *  电池信息结构体
 * ============================================================================ */

typedef struct
{
    uint16_t adc_raw;         /* ADC 原始值 */
    float    voltage_adc;     /* ADC 引脚电压 (V) */
    float    voltage_bat;     /* 电池实际电压 (V) */
    uint8_t  percentage;      /* 电量百分比 (0~100) */
} BatteryInfo_t;

/* ============================================================================
 *  函数声明
 * ============================================================================ */

/**
  * @brief  读取电池电量信息
  * @retval BatteryInfo_t 结构体, 包含电压和百分比
  */
BatteryInfo_t Battery_Read(void);

/**
  * @brief  获取电池电量百分比
  * @retval 0~100 (%)
  */
uint8_t Battery_GetPercentage(void);

/**
  * @brief  获取电池电压
  * @retval 电池电压 (V)
  */
float Battery_GetVoltage(void);

/**
  * @brief  获取最新的电池信息 (不触发新采样)
  * @retval 上次采样的 BatteryInfo_t
  */
BatteryInfo_t Battery_GetInfo(void);

/**
  * @brief  FreeRTOS 电池监控任务
  * @note   周期性读取电池电压并通过串口输出
  */
void StartBatteryTask(void *argument);

/* ============================================================================
 *  全局变量 (供 TouchGFX Model 读取)
 * ============================================================================ */

extern volatile uint8_t  g_battery_percentage;   /* 电池电量 0~100 */
extern volatile float     g_battery_voltage;      /* 电池电压 (V) */

#ifdef __cplusplus
}
#endif

#endif /* __BSP_BATTERY_H */

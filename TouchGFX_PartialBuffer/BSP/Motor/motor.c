/**
  ******************************************************************************
  * @file    motor.c
  * @brief   Vibration motor driver (PA3 / TIM5_CH4 PWM)
  *
  * @note    TIM5 时钟 = 240MHz (APB1×2), 振动频率 ~2kHz
  ******************************************************************************
  */
#include "./BSP/Motor/motor.h"
#include "tim.h"

#define TIM5_CLK_HZ      240000000UL
#define MOTOR_PWM_FREQ   2000UL
#define MOTOR_PERIOD     ((TIM5_CLK_HZ / MOTOR_PWM_FREQ) - 1)   /* 119999 */

/**
  * @brief  马达振动任务 (一次性, 运行后自删)
  */
static void Motor_Task(void *argument)
{
    (void)argument;
    extern TIM_HandleTypeDef htim5;

    /* 配置 PWM 频率和占空比 */
    uint32_t pulse = (MOTOR_PERIOD * MOTOR_DUTY) / 100;

    __HAL_TIM_SET_AUTORELOAD(&htim5, MOTOR_PERIOD);
    __HAL_TIM_SET_COMPARE(&htim5, TIM_CHANNEL_4, pulse);

    for (int i = 0; i < MOTOR_REPEAT; i++)
    {
        HAL_TIM_PWM_Start(&htim5, TIM_CHANNEL_4);
        osDelay(MOTOR_ON_MS);
        HAL_TIM_PWM_Stop(&htim5, TIM_CHANNEL_4);
        osDelay(MOTOR_OFF_MS);
    }

    /* 任务结束, 自删除 */
    osThreadExit();
}

/**
  * @brief  触发马达振动 (非阻塞)
  * @note   创建一次性任务, 线程安全, 可在 TouchGFX C++ 代码中调用
  */
void Motor_Vibrate(void)
{
    const osThreadAttr_t attr = {
        .name       = "motorVib",
        .stack_size = 256 * 4,
        .priority   = osPriorityNormal,
    };
    osThreadNew(Motor_Task, NULL, &attr);
}

/**
  * @brief  持续振动 (一直开, 用于测试)
  */
void Motor_TestOn(void)
{
    extern TIM_HandleTypeDef htim5;

    __HAL_TIM_SET_AUTORELOAD(&htim5, MOTOR_PERIOD);
    __HAL_TIM_SET_COMPARE(&htim5, TIM_CHANNEL_4, (MOTOR_PERIOD * MOTOR_DUTY) / 100);
    HAL_TIM_PWM_Start(&htim5, TIM_CHANNEL_4);
}

/**
  * @brief  停止振动
  */
void Motor_TestOff(void)
{
    extern TIM_HandleTypeDef htim5;
    HAL_TIM_PWM_Stop(&htim5, TIM_CHANNEL_4);
}

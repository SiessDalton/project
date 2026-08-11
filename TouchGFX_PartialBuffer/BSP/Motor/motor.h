/**
  ******************************************************************************
  * @file    motor.h
  * @brief   Vibration motor control (PA3 / TIM5_CH4 PWM)
  ******************************************************************************
  */
#ifndef __MOTOR_H
#define __MOTOR_H

#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 振动参数 */
#define MOTOR_ON_MS     200    /* 振动持续时间 */
#define MOTOR_OFF_MS    300    /* 振动间隔时间 */
#define MOTOR_REPEAT    20     /* 重复次数 → 总时长 ~10s */
#define MOTOR_DUTY      50     /* PWM 占空比 % */

/**
  * @brief  触发马达振动 (非阻塞, 创建一次性任务)
  */
void Motor_Vibrate(void);

/**
  * @brief  测试: 持续振动 (一直开)
  */
void Motor_TestOn(void);

/**
  * @brief  测试: 停止振动
  */
void Motor_TestOff(void);

#ifdef __cplusplus
}
#endif

#endif /* __MOTOR_H */

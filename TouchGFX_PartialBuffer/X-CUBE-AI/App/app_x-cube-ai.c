
/**
  ******************************************************************************
  * @file    app_x-cube-ai.c
  * @author  X-CUBE-AI C code generator
  * @brief   AI program body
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

 /*
  * Description
  *   v1.0 - Minimum template to show how to use the Embedded Client API
  *          model. Only one input and one output is supported. All
  *          memory resources are allocated statically (AI_NETWORK_XX, defines
  *          are used).
  *          Re-target of the printf function is out-of-scope.
  *   v2.0 - add multiple IO and/or multiple heap support
  *
  *   For more information, see the embeded documentation:
  *
  *       [1] %X_CUBE_AI_DIR%/Documentation/index.html
  *
  *   X_CUBE_AI_DIR indicates the location where the X-CUBE-AI pack is installed
  *   typical : C:\Users\[user_name]\STM32Cube\Repository\STMicroelectronics\X-CUBE-AI\7.1.0
  */

#ifdef __cplusplus
 extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/

#if defined ( __ICCARM__ )
#elif defined ( __CC_ARM ) || ( __GNUC__ )
#endif

/* System headers */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>
#include <string.h>

#include "app_x-cube-ai.h"
#include "main.h"
#include "ai_datatypes_defines.h"
#include "network.h"
#include "network_data.h"

/* USER CODE BEGIN includes */
#include "../../BSP/LD2410/ld2410.h"
#include "gpio.h"
/* USER CODE END includes */

/* IO buffers ----------------------------------------------------------------*/

#if !defined(AI_NETWORK_INPUTS_IN_ACTIVATIONS)
AI_ALIGNED(4) ai_i8 data_in_1[AI_NETWORK_IN_1_SIZE_BYTES];
ai_i8* data_ins[AI_NETWORK_IN_NUM] = {
data_in_1
};
#else
ai_i8* data_ins[AI_NETWORK_IN_NUM] = {
NULL
};
#endif

#if !defined(AI_NETWORK_OUTPUTS_IN_ACTIVATIONS)
AI_ALIGNED(4) ai_i8 data_out_1[AI_NETWORK_OUT_1_SIZE_BYTES];
ai_i8* data_outs[AI_NETWORK_OUT_NUM] = {
data_out_1
};
#else
ai_i8* data_outs[AI_NETWORK_OUT_NUM] = {
NULL
};
#endif

/* Activations buffers -------------------------------------------------------*/

AI_ALIGNED(32)
static uint8_t pool0[AI_NETWORK_DATA_ACTIVATION_1_SIZE];

ai_handle data_activations0[] = {pool0};

/* AI objects ----------------------------------------------------------------*/

static ai_handle ai_network_data = AI_HANDLE_NULL;

static ai_buffer* ai_input;
static ai_buffer* ai_output;

static void ai_log_err(const ai_error err, const char *fct)
{
  /* USER CODE BEGIN log */
  /* Note: may be called before scheduler starts, use HAL_UART directly */
  char buf[80];
  int len;
  if (fct)
    len = snprintf(buf, sizeof(buf), "AI Error (%s) - type=0x%02x code=0x%02x\r\n",
                   fct, err.type, err.code);
  else
    len = snprintf(buf, sizeof(buf), "AI Error - type=0x%02x code=0x%02x\r\n",
                   err.type, err.code);
  // HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, 100);

  /* 不再死循环，仅打印错误后返回 */
  /* USER CODE END log */
}

static int ai_boostrap(ai_handle *act_addr)
{
  ai_error err;

  /* Create and initialize an instance of the model */
  err = ai_network_create_and_init(&ai_network_data, act_addr, NULL);
  if (err.type != AI_ERROR_NONE) {
    ai_log_err(err, "ai_network_create_and_init");
    return -1;
  }

  ai_input = ai_network_inputs_get(ai_network_data, NULL);
  ai_output = ai_network_outputs_get(ai_network_data, NULL);

#if defined(AI_NETWORK_INPUTS_IN_ACTIVATIONS)
  /*  In the case where "--allocate-inputs" option is used, memory buffer can be
   *  used from the activations buffer. This is not mandatory.
   */
  for (int idx=0; idx < AI_NETWORK_IN_NUM; idx++) {
	data_ins[idx] = ai_input[idx].data;
  }
#else
  for (int idx=0; idx < AI_NETWORK_IN_NUM; idx++) {
	  ai_input[idx].data = data_ins[idx];
  }
#endif

#if defined(AI_NETWORK_OUTPUTS_IN_ACTIVATIONS)
  /*  In the case where "--allocate-outputs" option is used, memory buffer can be
   *  used from the activations buffer. This is no mandatory.
   */
  for (int idx=0; idx < AI_NETWORK_OUT_NUM; idx++) {
	data_outs[idx] = ai_output[idx].data;
  }
#else
  for (int idx=0; idx < AI_NETWORK_OUT_NUM; idx++) {
	ai_output[idx].data = data_outs[idx];
  }
#endif

  return 0;
}

int ai_run(void)
{
  ai_i32 batch;

  batch = ai_network_run(ai_network_data, ai_input, ai_output);
  if (batch != 1) {
    ai_log_err(ai_network_get_error(ai_network_data),
        "ai_network_run");
    return -1;
  }

  return 0;
}

/* USER CODE BEGIN 2 */

/**
 * @brief  Fill AI input buffer with LD2410 radar features
 *         Input: 5 floats [motion_dist, static_dist, motion_exist, static_exist, io]
 *         Normalized using StandardScaler: x_scaled = (x - mean) / scale
 *         MEAN:  [232.96, 233.47, 1.0, 1.0, 1.0]
 *         SCALE: [156.45, 156.61, 0.0,  0.0,  0.0]
 */
int acquire_and_process_data(ai_i8* data[])
{
  LD2410_Data_t *radar = LD2410_GetData();
  float *input = (float *)data[0];

  /* StandardScaler normalization (must match training) */
  input[0] = ((float)radar->moving_target.distance  - 232.96f) / 156.45f;
  input[1] = ((float)radar->stationary_target.distance - 233.47f) / 156.61f;
  input[2] = 0.0f;  /* motion_exist: always 1 in training, scale=0 -> 0 */
  input[3] = 0.0f;  /* static_exist: always 1 in training, scale=0 -> 0 */
  input[4] = 0.0f;  /* io: always 1 in training, scale=0 -> 0 */

  return 0;
}

/**
 * @brief  Read AI output — person detection probability (0.0 ~ 1.0)
 *         Stored in global variable for external access
 */
float ai_person_prob = 0.0f;

int post_process(ai_i8* data[])
{
  float *output = (float *)data[0];
  ai_person_prob = output[0];  /* sigmoid output: 0.0 ~ 1.0 */
  return 0;
}
/* USER CODE END 2 */

/* Entry points --------------------------------------------------------------*/

void MX_X_CUBE_AI_Init(void)
{
    /* USER CODE BEGIN 5 */
  /* Note: called before scheduler starts, use HAL_UART directly */
  {
    // char *msg = "\r\n[AI] Initializing...\r\n";
    // HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 100);
  }

  if (ai_boostrap(data_activations0) == 0) {
    // char *msg = "[AI] Init OK\r\n";
    // HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 100);
  } else {
    // char *msg = "[AI] Init FAILED\r\n";
    // HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 100);
  }
    /* USER CODE END 5 */
}

void MX_X_CUBE_AI_Process(void)
{
    /* USER CODE BEGIN 6 */
  int res = -1;

  // uart_send("TEMPLATE - run - main loop\r\n");

  if (ai_network_data) {

    do {
      /* 1 - acquire and pre-process input data */
      res = acquire_and_process_data(data_ins);
      /* 2 - process the data - call inference engine */
      if (res == 0)
        res = ai_run();
      /* 3- post-process the predictions */
      if (res == 0)
        res = post_process(data_outs);
    } while (res==0);
  }

  if (res) {
    ai_error err = {AI_ERROR_INVALID_STATE, AI_ERROR_CODE_NETWORK};
    ai_log_err(err, "Process has FAILED");
  }
    /* USER CODE END 6 */
}
#ifdef __cplusplus
}
#endif

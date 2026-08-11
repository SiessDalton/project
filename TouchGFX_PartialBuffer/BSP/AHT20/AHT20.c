#include "AHT20.h"

// 替换HAL_Delay为FreeRTOS的延时函数
#define AHT20_DELAY_MS(x)    vTaskDelay(pdMS_TO_TICKS(x))

/* 最新温湿度数据（供其他模块读取） */
volatile float aht20_temperature = 0.0f;
volatile float aht20_humidity    = 0.0f;

// AHT20初始化
uint8_t AHT20_Init(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd[3];
    uint8_t status;
    
    AHT20_DELAY_MS(40);   // 使用FreeRTOS延时
    
    // 发送初始化命令
    cmd[0] = AHT20_INIT;
    cmd[1] = 0x08;
    cmd[2] = 0x00;
    
    if (HAL_I2C_Master_Transmit(hi2c, AHT20_ADDRESS << 1, cmd, 3, HAL_MAX_DELAY) != HAL_OK) {
        return 1;
    }
    
    AHT20_DELAY_MS(40);
    
    // 检查状态寄存器
    if (HAL_I2C_Master_Receive(hi2c, AHT20_ADDRESS << 1, &status, 1, HAL_MAX_DELAY) != HAL_OK) {
        return 1;
    }
    
    return 0;
}

// 软复位
void AHT20_Reset(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd = AHT20_RESET;
    HAL_I2C_Master_Transmit(hi2c, AHT20_ADDRESS << 1, &cmd, 1, HAL_MAX_DELAY);
    AHT20_DELAY_MS(20);
}

// 读取温湿度
uint8_t AHT20_ReadData(I2C_HandleTypeDef *hi2c, float *temp, float *humi)
{
    uint8_t cmd[3];
    uint8_t buf[6];
    uint32_t data;
    
    // 1. 触发测量
    cmd[0] = AHT20_MEASURE;
    cmd[1] = AHT20_PARAM1;
    cmd[2] = AHT20_PARAM2;
    
    if (HAL_I2C_Master_Transmit(hi2c, AHT20_ADDRESS << 1, cmd, 3, HAL_MAX_DELAY) != HAL_OK) {
        return 1;
    }
    
    // 等待测量完成（使用FreeRTOS延时）
    uint8_t timeout = 100;
    uint8_t status;
    do {
        AHT20_DELAY_MS(1);
        if (HAL_I2C_Master_Receive(hi2c, AHT20_ADDRESS << 1, &status, 1, HAL_MAX_DELAY) != HAL_OK) {
            return 1;
        }
        timeout--;
        if (timeout == 0) {
            return 1;
        }
    } while ((status & 0x80) == 0x80);
    
    // 2. 读取数据
    if (HAL_I2C_Master_Receive(hi2c, AHT20_ADDRESS << 1, buf, 6, HAL_MAX_DELAY) != HAL_OK) {
        return 1;
    }
    
    // 数据解析
    data = ((uint32_t)buf[1] << 16) | ((uint32_t)buf[2] << 8) | buf[3];
    *humi = ((data >> 4) * 100.0f) / 1048576.0f;
    
    data = ((uint32_t)(buf[3] & 0x0F) << 16) | ((uint32_t)buf[4] << 8) | buf[5];
    *temp = (data * 200.0f) / 1048576.0f - 50.0f;
    
    return 0;
}

// AHT20任务函数
void StartAHT20Task(void *argument)
{
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }
  extern UART_HandleTypeDef huart1;
  float temperature, humidity;

  // HAL_UART_Transmit(&huart1, (uint8_t*)"[AHT20] Task start\r\n", 20, 200);

  // 初始化AHT20传感器（失败则重试）
  while (AHT20_Init(&hi2c3) != 0)
  {
    // HAL_UART_Transmit(&huart1, (uint8_t*)"[AHT20] Init fail, retry...\r\n", 29, 200);
    osDelay(2000);
  }
  // HAL_UART_Transmit(&huart1, (uint8_t*)"[AHT20] Init OK\r\n", 18, 200);

  for (;;) {
    // 读取温湿度数据
    if (AHT20_ReadData(&hi2c3, &temperature, &humidity) == 0)
		{
            aht20_temperature = temperature;
            aht20_humidity    = humidity;

    // {
    //     char buffer[64];
    //     int t = (int)(temperature * 10);
    //     int h = (int)(humidity * 10);
    //     int len = snprintf(buffer, sizeof(buffer),
    //                       "[AHT20] T=%d.%d H=%d.%d\r\n",
    //                       t / 10, t % 10, h / 10, h % 10);
    //     HAL_UART_Transmit(&huart1, (uint8_t*)buffer, len, 200);
    // }
    }
	// 	else
	// 	{
    //   // HAL_UART_Transmit(&huart1, (uint8_t*)"[AHT20] Read FAIL\r\n", 19, 200);
    // }

    // 每2秒读取一次（使用FreeRTOS延时）
    osDelay(2000);
  }
}

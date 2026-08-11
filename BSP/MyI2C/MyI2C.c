#include "MyI2C.h"

#define US_DELAY_TICKS  (SystemCoreClock / 1000000)

void HAL_Delay_us(uint32_t nus)
{
    uint32_t ticks = nus * US_DELAY_TICKS;
    while(ticks--) {
        __NOP();
    }
}

/* 新增：进入/退出临界区的宏 */
#define I2C_ENTER_CRITICAL()  taskENTER_CRITICAL()
#define I2C_EXIT_CRITICAL()   taskEXIT_CRITICAL()

void MyI2C_W_SCL(uint8_t BitValue)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, (GPIO_PinState)BitValue);
    HAL_Delay_us(10);
}

void MyI2C_W_SDA(uint8_t BitValue)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, (GPIO_PinState)BitValue);
    HAL_Delay_us(10);
}

uint8_t MyI2C_R_SDA(void)
{
    uint8_t BitValue;
    BitValue = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1);
    HAL_Delay_us(10);
    return BitValue;
}

void MyI2C_Start(void)
{
    I2C_ENTER_CRITICAL();  // 进入临界区
    MyI2C_W_SDA(1);
    MyI2C_W_SCL(1);
    MyI2C_W_SDA(0);
    MyI2C_W_SCL(0);
    I2C_EXIT_CRITICAL();   // 退出临界区
}

void MyI2C_Stop(void)
{
    I2C_ENTER_CRITICAL();
    MyI2C_W_SDA(0);
    MyI2C_W_SCL(1);
    MyI2C_W_SDA(1);
    I2C_EXIT_CRITICAL();
}

void MyI2C_SendByte(uint8_t Byte)
{
    uint8_t i;
    I2C_ENTER_CRITICAL();
    for(i = 0; i < 8; i++)
    {
        MyI2C_W_SDA(Byte & (0x80 >> i));
        MyI2C_W_SCL(1);
        MyI2C_W_SCL(0);
    }
    I2C_EXIT_CRITICAL();
}

uint8_t MyI2C_ReceiveByte(void)
{
    uint8_t i, Byte = 0x00;
    I2C_ENTER_CRITICAL();
    MyI2C_W_SDA(1);
    for(i = 0; i < 8; i++)
    {
        MyI2C_W_SCL(1);
        if(MyI2C_R_SDA() == 1)
        {
            Byte |= (0x80 >> i);
        }
        MyI2C_W_SCL(0);
    }
    I2C_EXIT_CRITICAL();
    return Byte;
}

void MyI2C_SendAck(uint8_t AckBit)
{
    I2C_ENTER_CRITICAL();
    MyI2C_W_SDA(AckBit);
    MyI2C_W_SCL(1);
    MyI2C_W_SCL(0);
    I2C_EXIT_CRITICAL();
}

uint8_t MyI2C_ReceiveAck(void)
{
    uint8_t AckBit;
    I2C_ENTER_CRITICAL();
    MyI2C_W_SDA(1);
    MyI2C_W_SCL(1);
    AckBit = MyI2C_R_SDA();
    MyI2C_W_SCL(0);
    I2C_EXIT_CRITICAL();
    return AckBit;
}

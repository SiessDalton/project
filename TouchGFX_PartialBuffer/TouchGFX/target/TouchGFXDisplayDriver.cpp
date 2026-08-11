/**
  ******************************************************************************
  * @file    TouchGFXDisplayDriver.cpp
  * @brief   TouchGFX Partial Buffer Display Driver for SPI LCD (16-bit + DMA)
  *
  *          Implements the two C-level callbacks required by the generated
  *          TouchGFXGeneratedHAL partial framebuffer strategy:
  *            - touchgfxDisplayDriverTransmitActive()
  *            - touchgfxDisplayDriverTransmitBlock()
  *
  *          Uses SPI 16-bit mode + DMA for pixel transfers.
  *          命令通过 lcd_set_address() 以 8-bit SPI 轮询发送,
  *          像素数据通过 DMA 异步发送, CPU 在传输期间可执行其他任务.
  ******************************************************************************
  */

#include <TouchGFXHAL.hpp>

extern "C"
{
#include "stm32h7xx_hal.h"
#include "lcd.h"
#include "lcd_port.h"

extern lcd lcd_desc;

/* Defined in TouchGFXGeneratedHAL.cpp */
extern void DisplayDriver_TransferCompleteCallback(void);
}

using namespace touchgfx;

static volatile int txActive = 0;

/**
 * @brief  Check if a SPI/DMA transfer is currently in progress.
 * @return 1 if busy, 0 if idle.
 */
extern "C"
int touchgfxDisplayDriverTransmitActive()
{
    return txActive;
}

/**
 * @brief  Transmit a block of pixels to the LCD via SPI 16-bit + DMA.
 *
 *         1. Set LCD address window via SPI commands (8-bit polling)
 *         2. Start DMA transfer for pixel data (16-bit, async)
 *         3. DMA completion handled by HAL_SPI_TxCpltCallback()
 *
 * @note   16-bit SPI 模式下无需字节交换:
 *         - SPI 硬件 MSB 先发, 恰好匹配 ST7789/ILI9488 大端序
 *         - 内存中 RGB565 uint16_t 直接发送即可
 *
 * @param  pixels  Pointer to RGB565 pixel data (from ManyBlockAllocator)
 * @param  x       Left coordinate of the block
 * @param  y       Top coordinate of the block
 * @param  w       Width of the block in pixels
 * @param  h       Height of the block in pixels
 */
extern "C"
void touchgfxDisplayDriverTransmitBlock(const uint8_t* pixels, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint32_t len = (uint32_t)w * (uint32_t)h * 2;  /* 字节数 */

    /* Set LCD address window (uses 8-bit SPI for commands) */
    lcd_set_address(&lcd_desc, x, y, x + w - 1, y + h - 1);

    /* Start DMA transfer (16-bit SPI mode, async) */
    txActive = 1;
    lcd_write_bulk_dma(lcd_desc.io, (uint8_t*)pixels, len);
    /* DMA 完成后 HAL_SPI_TxCpltCallback 会被调用 */
}

/* HAL_SPI_TxCpltCallback is defined in TouchGFXHAL.cpp */

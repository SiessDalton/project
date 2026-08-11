/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : TouchGFXHAL.cpp
  ******************************************************************************
  * This file was created by TouchGFX Generator 4.25.0. This file is only
  * generated once! Delete this file from your project and re-generate code
  * using STM32CubeMX or change this file manually to update it.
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

#include <TouchGFXHAL.hpp>

/* USER CODE BEGIN TouchGFXHAL.cpp */

extern "C"
{
#include <string.h>
#include "lcd.h"
#include "spi.h"
#include "tim.h"
#include "cmsis_os2.h"
extern lcd lcd_desc;

}


using namespace touchgfx;

/**
 * @brief  脏矩形区域哈希：比对 dirty rect 区域像素
 *
 *   小 rect (≤ 4096 像素): 逐像素哈希, 精确检测动画帧变化
 *   大 rect (> 4096 像素): 逐行采样, 每行取 4 个均匀分布点
 *
 *   小 rect 典型 (200×200 动画): 40000 像素 ≈ 170µs — 远小于 SPI 传输
 *   大 rect 典型 (480×320 全屏): 320行 × 4点 = 1280 次读取 ≈ 5µs
 */
static uint32_t rect_hash(const uint16_t* fb, uint16_t x, uint16_t y,
                           uint16_t w, uint16_t h, uint16_t stride)
{
    uint32_t hash = 0x811c9dc5;
    uint32_t pixels = (uint32_t)w * h;

    if (pixels <= 4096)
    {
        /* 小 rect: 逐像素精确哈希 */
        for (uint16_t row = 0; row < h; row++)
        {
            const uint16_t* line = fb + (y + row) * stride + x;
            for (uint16_t col = 0; col < w; col++)
            {
                hash ^= (uint32_t)line[col];
                hash *= 0x01000193;
            }
        }
    }
    else
    {
        /* 大 rect: 每行取 4 个均匀分布采样点 */
        for (uint16_t row = 0; row < h; row++)
        {
            const uint16_t* line = fb + (y + row) * stride + x;
            hash ^= (uint32_t)line[0];
            hash *= 0x01000193;
            hash ^= (uint32_t)line[w / 4];
            hash *= 0x01000193;
            hash ^= (uint32_t)line[w / 2];
            hash *= 0x01000193;
            hash ^= (uint32_t)line[w - 1];
            hash *= 0x01000193;
        }
    }
    return hash;
}

/* 上一次 flush 的 rect 哈希 + rect 参数，用于去重 */
static uint32_t lastRectHash = 0;
static touchgfx::Rect lastRect(0, 0, 0, 0);

void TouchGFXHAL::initialize()
{
    // Calling parent implementation of initialize().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.
    // Please note, HAL::initialize() must be called to initialize the framework.

    lcd_init_dev(&lcd_desc, LCD_3_50_INCH, LCD_ROTATE_90);
    HAL_TIM_Base_Start_IT(&htim6);
    registerTaskDelayFunction(&OSWrappers::taskDelay);
    setFrameRefreshStrategy(REFRESH_STRATEGY_DEFAULT);
    TouchGFXGeneratedHAL::initialize();
}

/**
 * Gets the frame buffer address used by the TFT controller.
 *
 * @return The address of the frame buffer currently being displayed on the TFT.
 */
uint16_t* TouchGFXHAL::getTFTFrameBuffer() const
{
    // Calling parent implementation of getTFTFrameBuffer().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    return TouchGFXGeneratedHAL::getTFTFrameBuffer();
}

/**
 * Sets the frame buffer address used by the TFT controller.
 *
 * @param [in] address New frame buffer address.
 */
void TouchGFXHAL::setTFTFrameBuffer(uint16_t* address)
{
    // Calling parent implementation of setTFTFrameBuffer(uint16_t* address).
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    TouchGFXGeneratedHAL::setTFTFrameBuffer(address);
}

/**
 * This function is called whenever the framework has performed a partial draw.
 *
 * @param rect The area of the screen that has been drawn, expressed in absolute coordinates.
 *
 * @see flushFrameBuffer().
 *
 * 全帧 DMA + 软件 VSync + 帧间延迟：
 *   - 脏矩形去重：内容未变则跳过传输（静态画面零闪烁）
 *   - SPI 25MHz：降低 EMI
 *   - 全帧 DMA：3 次分块传输（vs 逐行 200+ 次），电流包络更平滑
 *   - 帧间延迟 5ms：电源充分恢复，消除明暗抖动
 *   - 软件 VSync：对齐 LCD 60Hz 刷新周期
 */
void TouchGFXHAL::flushFrameBuffer(const touchgfx::Rect& rect)
{
    if (rect.width == 0 || rect.height == 0)
        return;

    uint16_t* fb = getClientFrameBuffer();

    /* 脏矩形去重：同一 rect 区域像素未变则跳过 SPI 传输 */
    uint32_t hash = rect_hash(fb, rect.x, rect.y, rect.width, rect.height, 480);
    if (hash == lastRectHash && rect.x == lastRect.x && rect.y == lastRect.y
        && rect.width == lastRect.width && rect.height == lastRect.height)
    {
        TouchGFXGeneratedHAL::flushFrameBuffer(rect);
        return;
    }
    lastRectHash = hash;
    lastRect = rect;

    /* 等待前一帧 DMA 完成, 期间让出 CPU 给触摸等任务 */
    while (HAL_SPI_GetState(&hspi1) != HAL_SPI_STATE_READY)
        osDelay(1);

    /* D-Cache 维护：确保 DMA 读到最新像素数据 */
    SCB_CleanDCache_by_Addr((uint32_t*)fb, 480 * 320 * 2);
    __DSB();

    /* 全帧 DMA 传输（分块 ≤ 65535 halfwords）
     * osDelay(1) 让出 CPU 给触摸任务 */
    lcd_set_address(&lcd_desc, 0, 0, 479, 319);
    lcd_io_dc(lcd_desc.io, 1);

    uint32_t pixelCount = 480 * 320;
    uint16_t* txBuf = fb;
    while (pixelCount > 0)
    {
        uint16_t chunk = (pixelCount > 0xFFFF) ? 0xFFFF : (uint16_t)pixelCount;
        __DSB();
        HAL_SPI_Transmit_DMA(&hspi1, (uint8_t *)txBuf, chunk);
        while (HAL_SPI_GetState(&hspi1) != HAL_SPI_STATE_READY)
            osDelay(1);
        txBuf    += chunk;
        pixelCount -= chunk;
    }

    /* 帧间延迟：平滑电流尖峰 */
    osDelay(1);

    /* 通知 TouchGFX 框架 flush 已完成 */
    TouchGFXGeneratedHAL::flushFrameBuffer(rect);
}

bool TouchGFXHAL::blockCopy(void* RESTRICT dest, const void* RESTRICT src, uint32_t numBytes)
{
    return TouchGFXGeneratedHAL::blockCopy(dest, src, numBytes);
}

/**
 * Configures the interrupts relevant for TouchGFX. This primarily entails setting
 * the interrupt priorities for the DMA and LCD interrupts.
 */
void TouchGFXHAL::configureInterrupts()
{
    // Calling parent implementation of configureInterrupts().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    TouchGFXGeneratedHAL::configureInterrupts();
}

/**
 * Used for enabling interrupts set in configureInterrupts()
 */
void TouchGFXHAL::enableInterrupts()
{
    // Calling parent implementation of enableInterrupts().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    TouchGFXGeneratedHAL::enableInterrupts();
}

/**
 * Used for disabling interrupts set in configureInterrupts()
 */
void TouchGFXHAL::disableInterrupts()
{
    // Calling parent implementation of disableInterrupts().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    TouchGFXGeneratedHAL::disableInterrupts();
}

/**
 * Configure the LCD controller to fire interrupts at VSYNC. Called automatically
 * once TouchGFX initialization has completed.
 */
void TouchGFXHAL::enableLCDControllerInterrupt()
{
    // Calling parent implementation of enableLCDControllerInterrupt().
    //
    // To overwrite the generated implementation, omit the call to the parent function
    // and implement the needed functionality here.

    TouchGFXGeneratedHAL::enableLCDControllerInterrupt();
}

bool TouchGFXHAL::beginFrame()
{
    return TouchGFXGeneratedHAL::beginFrame();
}

void TouchGFXHAL::endFrame()
{
    TouchGFXGeneratedHAL::endFrame();
}

extern "C"
void touchgfxTickHandler()
{
    OSWrappers::signalVSync();
}

/**
 * SPI DMA 传输完成回调（由 DMA1_Stream0 中断触发）。
 *
 * flushFrameBuffer 中采用分块 DMA + 轮询 GetState 方式等待每块完成，
 * 回调本身无需额外操作。HAL 内部会自动将 SPI 状态转为 READY，
 * 主循环的 while(GetState) 即可退出。
 */
extern "C"
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
    (void)hspi;
}
/* USER CODE END TouchGFXHAL.cpp */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/

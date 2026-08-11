/**
  * LCD 底层接口实现 (SPI 16-bit + DMA 模式)
  *
  * SPI 默认运行在 16-bit 模式以获得最大吞吐量。
  * 发送命令/字节数据时临时切换到 8-bit 模式，发送完成后切回 16-bit。
  * 像素批量传输使用 DMA 异步发送，CPU 无需等待。
  */

#include "main.h"
#include "lcd.h"
#include "lcd_port.h"

extern SPI_HandleTypeDef hspi1;

/* ---- SPI 数据宽度快速切换 (直接操作寄存器, 避免 HAL 重初始化开销) ---- */

static inline void spi_set_8bit(void)
{
    MODIFY_REG(hspi1.Instance->CFG1, SPI_CFG1_DSIZE, SPI_DATASIZE_8BIT);
}

static inline void spi_set_16bit(void)
{
    MODIFY_REG(hspi1.Instance->CFG1, SPI_CFG1_DSIZE, SPI_DATASIZE_16BIT);
}

/************ Hardware Port ************/
void lcd_delay(uint32_t delay)
{
    HAL_Delay(delay);
}

static void lcd_io_ctrl(gpio_io *io, bool flag)
{
    if (io && io->port)
        HAL_GPIO_WritePin(io->port, io->pin, (GPIO_PinState)(flag ^ io->invert));
}

/************ GPIO ************/
void lcd_io_rst(lcd_io *lcdio, bool flag)
{
    lcd_io_ctrl(&lcdio->rst, flag);
}

void lcd_io_bl(lcd_io *lcdio, bool flag)
{
    lcd_io_ctrl(&lcdio->bl, flag);
}

void lcd_io_cs(lcd_io *lcdio, bool flag)
{
    lcd_io_ctrl(&lcdio->cs, flag);
}

void lcd_io_dc(lcd_io *lcdio, bool flag)
{
    lcd_io_ctrl(&lcdio->dc, flag);
}

/************ SPI (16-bit 默认模式, 命令传输临时切 8-bit) ************/

/**
 * @brief  写寄存器命令 (DC=0, 8-bit)
 */
void lcd_write_reg(lcd_io *lcdio, uint8_t data)
{
    lcd_io_dc(lcdio, 0);
    spi_set_8bit();
    HAL_SPI_Transmit(lcdio->spi, &data, 1, 0xffff);
    spi_set_16bit();
}

/**
 * @brief  写单字节数据/参数 (DC=1, 8-bit)
 */
void lcd_write_byte(lcd_io *lcdio, uint8_t data)
{
    lcd_io_dc(lcdio, 1);
    spi_set_8bit();
    HAL_SPI_Transmit(lcdio->spi, &data, 1, 0xffff);
    spi_set_16bit();
}

/**
 * @brief  写16-bit像素 (16-bit SPI 模式直接发送)
 * @note   16-bit SPI 模式下 MSB 先发, 恰好匹配 ST7789 大端序要求
 */
void lcd_write_halfword(lcd_io *lcdio, uint16_t data)
{
    lcd_io_dc(lcdio, 1);
    HAL_SPI_Transmit(lcdio->spi, (uint8_t*)&data, 1, 0xffff);
}

/**
 * @brief  批量写像素数据 (8-bit 轮询模式, 用于初始化等场景)
 * @param  data: 数据指针
 * @param  len:  字节数
 */
void lcd_write_bulk(lcd_io *lcdio, uint8_t *data, uint32_t len)
{
    lcd_io_dc(lcdio, 1);
    spi_set_8bit();
    HAL_SPI_Transmit(lcdio->spi, data, (uint16_t)len, 0xffff);
    spi_set_16bit();
}

/**
 * @brief  DMA 异步批量传输 (16-bit SPI 模式)
 *         启动后立即返回, 完成时触发 HAL_SPI_TxCpltCallback
 * @param  data  数据缓冲区 (必须 2 字节对齐)
 * @param  len   字节数 (必须为偶数)
 */
void lcd_write_bulk_dma(lcd_io *lcdio, uint8_t* data, uint32_t len)
{
    lcd_io_dc(lcdio, 1);
    spi_set_16bit();
    HAL_SPI_Transmit_DMA(lcdio->spi, data, (uint16_t)(len / 2));
}

/**
 * HAL_SPI_TxCpltCallback 由 HAL 驱动 __weak 定义,
 * 在 TouchGFXDisplayDriver.cpp 中实现以通知 TouchGFX 传输完成。
 * lcd_spi_dma_complete() 由该回调调用, 用于应用层扩展。
 */

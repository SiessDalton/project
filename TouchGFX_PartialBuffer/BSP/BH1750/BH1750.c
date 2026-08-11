#include "./BSP/BH1750/BH1750.h"
#include "main.h"
#include "task.h"

/* ========================================================================
 *  软件 PWM 参数 (基于 DWT 微秒级延时)
 *  PWM_STEP_US = 每步延时 (µs)
 *  PWM_STEPS   = 步数 (分辨率)
 *  周期 = PWM_STEP_US × PWM_STEPS
 *  例: 50µs × 100步 = 5ms → 200Hz, 亮度 1% 步进, 无闪烁
 * ======================================================================== */
#define PWM_STEP_US      50     /* 每步延时 (µs) */
#define PWM_STEPS       100     /* 步数 (即亮度分辨率 %) */
#define SYSTEM_CORE_CLOCK  480000000UL  /* CPU 主频 480MHz */

/* 自动调光: 光照 → 亮度映射表 (lux, brightness%) */
#define LUX_LEVEL_0     10     /* 极暗 */
#define LUX_LEVEL_1     50     /* 暗 */
#define LUX_LEVEL_2    200     /* 室内正常 */
#define LUX_LEVEL_3   1000     /* 明亮 */

#define BRIGHTNESS_0     5     /* 极暗时亮度 (%) */
#define BRIGHTNESS_1    20     /* 暗环境亮度 (%) */
#define BRIGHTNESS_2    50     /* 室内亮度 (%) */
#define BRIGHTNESS_3    80     /* 明亮环境亮度 (%) */
#define BRIGHTNESS_4   100     /* 强光亮度 (%) */

/* 光照读取周期 (ms) */
#define LUX_READ_INTERVAL_MS  100

/* 全局变量 */
static volatile uint8_t g_brightness_percent = 50;  /* 当前实际亮度 (PWM 使用) */
static volatile uint8_t g_brightness_target  = 50;  /* 目标亮度 (BH1750 设置) */
static volatile uint8_t g_pwm_counter = 0;

/* 平滑过渡: 自适应步进, 大差值快速到位, 小差值平滑过渡 */
#define SMOOTH_INTERVAL    4     /* 每隔多少个 PWM yield 周期调一次 (4 × 500µs = 2ms) */

/* 光照滤波参数 (指数移动平均, 新值权重 ~6%) */
#define LUX_FILTER_SHIFT   2     /* 右移 2 位 = 权重 25% */
static double g_lux_filtered = 0.0;  /* 滤波后的光照值 */
volatile uint8_t bh1750_auto_enabled = 0;  /* 自动亮度开关, 默认关闭 */

/* -----------------------------------------------------------------------
 *  DWT 微秒级精确延时 (Cortex-M7 内置 Data Watchpoint and Trace)
 * ----------------------------------------------------------------------- */
static void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  /* 使能 DWT */
    DWT->CYCCNT = 0;                                   /* 清零周期计数器 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;               /* 启动计数 */
}

static inline void dwt_delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SYSTEM_CORE_CLOCK / 1000000UL);
    while ((DWT->CYCCNT - start) < ticks);
}

/* -----------------------------------------------------------------------
 *  LCD 背光控制接口
 * ----------------------------------------------------------------------- */

void LCD_Backlight_Init(void)
{
    /* LCD_LED (PE0) 在 MX_GPIO_Init 中已初始化为 GPIO_Output */
    /* 默认关闭背光, 等 PWM 任务启动后自动开启 */
    HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);
    g_brightness_percent = 50;
    g_brightness_target  = 50;
}

void LCD_SetBrightness(uint8_t percent)
{
    if (percent > 100) percent = 100;
    g_brightness_target = percent;  /* 设置目标, PWM 任务会平滑过渡 */
}

uint8_t LCD_GetBrightness(void)
{
    return g_brightness_percent;
}

/* -----------------------------------------------------------------------
 *  软件 PWM 任务 (DWT 微秒延时, 200Hz)
 *
 *  原理: 每 50µs 执行一步, 100 步一个周期 = 5ms = 200Hz
 *        步数 < 占空比时输出高电平, 否则低电平
 *  200Hz 远超人眼闪烁阈值 (~100Hz), 肉眼不可见闪烁
 * ----------------------------------------------------------------------- */
void StartBacklightPWMTask(void *argument)
{
    (void)argument;
    extern volatile uint8_t g_low_power_active;
    extern volatile uint8_t bh1750_auto_enabled;
    while (g_low_power_active) { osDelay(1000); }

    dwt_init();
    g_pwm_counter = 0;
    uint16_t smooth_tick = 0;

    for (;;)
    {
        /* 低功耗模式: 关背光, 等待唤醒 */
        if (g_low_power_active)
        {
            HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);
            g_pwm_counter = 0;
            smooth_tick   = 0;
            osDelay(200);
            continue;
        }

        /* 非自动亮度模式: 背光全亮, 不做 PWM 调光 */
        if (!bh1750_auto_enabled)
        {
            HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);
            g_brightness_percent = PWM_STEPS;
            g_brightness_target  = PWM_STEPS;
            g_pwm_counter = 0;
            smooth_tick   = 0;
            osDelay(50);
            continue;
        }

        uint8_t duty = g_brightness_percent;

        if (duty == 0)
        {
            HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);
        }
        else if (duty >= PWM_STEPS)
        {
            HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);
        }
        else
        {
            if (g_pwm_counter < duty)
                HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);
            else
                HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_RESET);
        }

        g_pwm_counter++;
        if (g_pwm_counter >= PWM_STEPS)
            g_pwm_counter = 0;

        /* 微秒级延时, 不经过 FreeRTOS 调度 */
        dwt_delay_us(PWM_STEP_US);

        /* 每 10 步 (500µs) 让出一次 CPU, 给同优先级任务运行机会 */
        if ((g_pwm_counter % 10) == 0)
        {
            /* ---- 平滑亮度过渡 (自适应步进) ---- */
            smooth_tick++;
            if (smooth_tick >= SMOOTH_INTERVAL)
            {
                smooth_tick = 0;
                uint8_t cur = g_brightness_percent;
                uint8_t tgt = g_brightness_target;
                if (cur != tgt)
                {
                    uint8_t diff = (cur > tgt) ? (cur - tgt) : (tgt - cur);
                    uint8_t step = diff / 5;        /* 步进 = 差值的 20%, 更快到位 */
                    if (step < 1) step = 1;         /* 最小 1% */
                    if (step > 10) step = 10;       /* 最大 10% */
                    if (cur < tgt)
                    {
                        cur += step;
                        if (cur > tgt) cur = tgt;
                    }
                    else
                    {
                        cur -= step;
                        if (cur < tgt) cur = tgt;
                    }
                    g_brightness_percent = cur;
                }
            }

            taskYIELD();
        }
    }
}

/* -----------------------------------------------------------------------
 *  BH1750 初始化
 * ----------------------------------------------------------------------- */
void BH1750_Init(void)
{
    MyI2C_Start();
    MyI2C_SendByte(BH1750_ADDR_WRITE);
    MyI2C_ReceiveAck();

    MyI2C_SendByte(BH1750_POWER_ON);   //上电
    MyI2C_ReceiveAck();

    MyI2C_SendByte(BH1750_RESET);   //复位
    MyI2C_ReceiveAck();

    MyI2C_Stop();

    vTaskDelay(pdMS_TO_TICKS(100));

    /* 启动连续高分辨率模式1 (传感器持续测量, 读取无需等待) */
    MyI2C_Start();
    MyI2C_SendByte(BH1750_ADDR_WRITE);
    MyI2C_ReceiveAck();
    MyI2C_SendByte(BH1750_CONT_H_MODE1);
    MyI2C_ReceiveAck();
    MyI2C_Stop();

    vTaskDelay(pdMS_TO_TICKS(120));  /* 首次测量等待 */
}

/* -----------------------------------------------------------------------
 *  BH1750 读取光照强度 (连续模式, 无需等待)
 * ----------------------------------------------------------------------- */
double BH1750_ReadLux(void)
{
    uint8_t HByte, LByte;
    uint16_t data;
    double lux;

    /* 直接读取2字节 (连续模式下传感器自动持续测量) */
    MyI2C_Start();
    MyI2C_SendByte(BH1750_ADDR_READ);
    MyI2C_ReceiveAck();

    HByte = MyI2C_ReceiveByte();   //高8位
    MyI2C_SendAck(0);   //主机应答

    LByte = MyI2C_ReceiveByte();   //低8位
    MyI2C_SendAck(1);   //主机非应答

    MyI2C_Stop();

    //合并数据并计算光照强度
    data = (HByte << 8) | LByte;
    lux = (double)data / 1.2;

    return lux;
}

/* -----------------------------------------------------------------------
 *  光照 → 亮度映射
 *
 *  分段线性插值:
 *    0~10 lux     →  5%   (极暗, 防止全黑)
 *   10~50 lux     →  5% ~ 20%
 *   50~200 lux    → 20% ~ 50%
 *  200~1000 lux   → 50% ~ 80%
 *   >1000 lux     → 80% ~ 100%
 * ----------------------------------------------------------------------- */
static uint8_t lux_to_brightness(double lux)
{
    if (lux < LUX_LEVEL_0)
        return BRIGHTNESS_0;

    if (lux < LUX_LEVEL_1)
        return BRIGHTNESS_0 + (uint8_t)((lux - LUX_LEVEL_0) *
               (BRIGHTNESS_1 - BRIGHTNESS_0) / (LUX_LEVEL_1 - LUX_LEVEL_0));

    if (lux < LUX_LEVEL_2)
        return BRIGHTNESS_1 + (uint8_t)((lux - LUX_LEVEL_1) *
               (BRIGHTNESS_2 - BRIGHTNESS_1) / (LUX_LEVEL_2 - LUX_LEVEL_1));

    if (lux < LUX_LEVEL_3)
        return BRIGHTNESS_2 + (uint8_t)((lux - LUX_LEVEL_2) *
               (BRIGHTNESS_3 - BRIGHTNESS_2) / (LUX_LEVEL_3 - LUX_LEVEL_2));

    /* lux >= 1000: 线性推到 100% */
    if (lux >= 5000)
        return BRIGHTNESS_4;

    return BRIGHTNESS_3 + (uint8_t)((lux - LUX_LEVEL_3) *
           (BRIGHTNESS_4 - BRIGHTNESS_3) / (5000 - LUX_LEVEL_3));
}

/* -----------------------------------------------------------------------
 *  BH1750 光照读取 + 自动调光任务
 *
 *  功能:
 *    1. 初始化 BH1750
 *    2. 周期读取光照强度 (每 2 秒)
 *    3. 根据 lux 值自动调整 LCD 背光亮度
 *    4. 通过串口打印当前光照和亮度
 * ----------------------------------------------------------------------- */
void StartBH1750Task(void *argument)
{
    (void)argument;
    extern volatile uint8_t g_low_power_active;
    while (g_low_power_active) { osDelay(1000); }

    /* 初始化 BH1750 */
    BH1750_Init();

    /* 首次读取, 初始化滤波值 */
    g_lux_filtered = BH1750_ReadLux();

    double lux_raw;
    uint8_t brightness;
    uint8_t last_set = 50;  /* 上次实际设置的亮度, 用于迟滞判断 */

    for (;;)
    {
        /* 自动亮度关闭时跳过调节 */
        if (!bh1750_auto_enabled)
        {
            osDelay(LUX_READ_INTERVAL_MS);
            continue;
        }

        /* 读取光照强度 (连续模式, 无阻塞) */
        lux_raw = BH1750_ReadLux();

        /* 指数移动平均滤波 */
        g_lux_filtered = g_lux_filtered - (g_lux_filtered - lux_raw) / (1 << LUX_FILTER_SHIFT);

        /* 映射到亮度百分比 */
        brightness = lux_to_brightness(g_lux_filtered);

        /* 迟滞判断: 差值 > 8% 才更新, 防抖但保持响应 */
        int16_t diff = (int16_t)brightness - (int16_t)last_set;
        if (diff > 8 || diff < -8)
        {
            LCD_SetBrightness(brightness);
            last_set = brightness;
        }

        osDelay(LUX_READ_INTERVAL_MS);
    }
}

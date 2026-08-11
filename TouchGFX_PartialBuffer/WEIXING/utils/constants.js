/**
 * constants.js - 智能桌面助手项目参数常量
 * 所有参数值均来源于 STM32 项目源码中的 #define 配置
 * 用于微信小程序中显示和引用，确保与硬件端一致
 */

// ======================== 设备连接 ========================
const DEVICE = {
  DEFAULT_PORT: 80,
  PING_TIMEOUT: 3000,         // 连接检测超时 (ms)
  POLL_INTERVAL: 5000,        // 默认轮询间隔 (ms)
  FAST_POLL_INTERVAL: 2000,   // 快速轮询间隔 (ms)
  SLOW_POLL_INTERVAL: 10000,  // 慢速轮询间隔 (ms)
}

// ======================== 显示参数 (TouchGFXConfiguration.cpp:38) ========================
const DISPLAY = {
  WIDTH: 480,
  HEIGHT: 320,
  BPP: 16,                    // RGB565
  TYPE: 'ST7789',
  INTERFACE: 'SPI1',
  ORIENTATION: 'landscape',
}

// ======================== MCU 参数 (main.c SystemClock_Config) ========================
const MCU = {
  MODEL: 'STM32H743VIT6',
  CORE: 'Cortex-M7',
  SYSCLK_MHZ: 480,
  HCLK_MHZ: 240,
  APB1_MHZ: 120,
  APB2_MHZ: 120,
  PLL_SOURCE: 'HSE (25MHz)',
  PLL_CONFIG: { M: 5, N: 192, P: 2, Q: 5, R: 2 },
  VOLTAGE_SCALE: 'Scale0',
  FLASH_LATENCY: 4,
}

// ======================== QSPI Flash (QSPI_Flash.h) ========================
const QSPI_FLASH = {
  MODEL: 'W25Q64',
  SIZE_MB: 8,
  JEDEC_ID: '0xEF4018',
  PAGE_SIZE: 256,             // 字节
  MEMORY_ADDR: '0x90000000',
  CLOCK_MHZ: 60,
  MODE: 'Quad SPI (1-4-4)',
}

// ======================== AI 参数 (freertos.c:395-397) ========================
const AI = {
  MODEL_NAME: 'ld2410_person',
  THRESHOLD: 0.6,             // AI_THRESHOLD - 人员检测阈值
  WAKE_COUNT: 5,              // PERSON_WAKE_COUNT - 低功耗唤醒次数
  INPUT_FEATURES: [
    'motion_dist',
    'static_dist',
    'motion_exist',
    'static_exist',
    'io'
  ],
  FRAMEWORK: 'X-CUBE-AI v2.2.0',
}

// ======================== FreeRTOS (FreeRTOSConfig.h) ========================
const FREERTOS = {
  VERSION: 'V10.6.2',
  TICK_RATE_HZ: 1000,
  MAX_PRIORITIES: 56,
  TOTAL_HEAP: 81920,          // bytes
  MIN_STACK: 128,             // words
  CMSIS_WRAPPER: 'CMSIS-RTOS V2',
  HEAP_IMPL: 'heap_4',
}

// ======================== 传感器地址 ========================
const SENSORS = {
  AHT20_I2C_ADDR: '0x38',     // AHT20.h:12
  BH1750_I2C_ADDR: '0x46',    // BH1750.h:11 (ADDR=GND)
  AHT20_I2C_BUS: 'I2C3',
  BH1750_I2C_BUS: 'SW I2C (PB0=SCL, PB1=SDA)',
  LD2410_UART: 'USART6 (9600-8-N-1)',
  ASRPRO_UART: 'USART3 (9600-8-N-1)',
  OPENMV_UART: 'UART7 (115200-8-N-1)',
  MQ4_ADC: 'ADC1 CH18 (PA4)',
}

// ======================== 通信协议 ========================
const PROTOCOLS = {
  LD2410: {
    FRAME_HEADER: [0xF4, 0xF3, 0xF2, 0xF1],
    FRAME_TAIL: [0xF8, 0xF7, 0xF6, 0xF5],
    CMD_PREFIX: [0xFD, 0xFC, 0xFB, 0xFA],
  },
  ASRPRO: {
    HEX_FRAME_HEAD: 0xAA,
    HEX_FRAME_TAIL: 0x55,
    TEXT_MODE_DELIMITER: '\r\n',
  },
  OPENMV: {
    FRAME_HEAD: [0xAA, 0xBB],
    FRAME_TAIL: 0x55,
  },
}

// ======================== WiFi 配置 (ESP32C3.h) ========================
const WIFI = {
  SSID: 'WIFI_ESP',           // ESP32C3.h:34
  PASSWORD: '88888888',       // ESP32C3.h:35
  MODULE: 'ESP32C3',
  UART: 'USART2 (115200-8-N-1, HW Flow Control)',
  WEATHER_API: 'wttr.in',
  TIME_API: 'worldtimeapi.org',
  DEEPSEEK_MODEL: 'deepseek-reasoner',  // ESP32C3.h:30
}

// ======================== GPIO 引脚 (main.h) ========================
const GPIO = {
  LCD_CS:   { port: 'E', pin: 4 },
  LCD_DC:   { port: 'E', pin: 5 },
  LCD_RST:  { port: 'E', pin: 6 },
  LCD_LED:  { port: 'E', pin: 0 },
  LED_R:    { port: 'C', pin: 0 },
  LED_G:    { port: 'C', pin: 1 },
  LED_B:    { port: 'C', pin: 2 },
  BUZZER:   { port: 'A', pin: 2 },
  MOTOR:    { port: 'A', pin: 3 },
  MQ4_ADC:  { port: 'A', pin: 4 },
  TP_CS:    { port: 'A', pin: 0 },
  TP_IRQ:   { port: 'A', pin: 1 },
}

// ======================== 屏幕语音导航命令 (ASRPRO.h ASRPRO_ScreenCmd_t) ========================
const SCREEN_COMMANDS = {
  HOME:  { cmd: 'HOME',  label: '返回主页', icon: 'home',  screen: 'HomeScreen' },
  STUDY: { cmd: 'STUDY', label: '专注模式', icon: 'focus', screen: 'HomeScreen_1' },
  SLEEP: { cmd: 'SLEEP', label: '助眠模式', icon: 'sleep', screen: 'HomeScreen_2' },
  TIMER: { cmd: 'TIMER', label: '定时功能', icon: 'timer', screen: 'HomeScreen_1' },
  MORE:  { cmd: 'MORE',  label: '更多功能', icon: 'more',  screen: 'Screen1' },
  TEMP:  { cmd: 'TEMP',  label: '实时温度', icon: 'temp',  screen: 'Screen2' },
  BRON:  { cmd: 'BRON',  label: '自动亮度开', icon: 'brightness-on',  screen: '-' },
  BROF:  { cmd: 'BROF',  label: '自动亮度关', icon: 'brightness-off',  screen: '-' },
  HLTH:  { cmd: 'HLTH',  label: '健康检测', icon: 'health', screen: 'Screen3' },
  PTON:  { cmd: 'PTON',  label: '坐姿识别开', icon: 'posture-on',  screen: 'Screen3' },
  PTOF:  { cmd: 'PTOF',  label: '坐姿识别关', icon: 'posture-off',  screen: 'Screen3' },
  FTON:  { cmd: 'FTON',  label: '疲劳检测开', icon: 'fatigue-on',  screen: 'Screen3' },
  FTOF:  { cmd: 'FTOF',  label: '疲劳检测关', icon: 'fatigue-off',  screen: 'Screen3' },
}

// ======================== 设备控制命令 ========================
const CONTROL_COMMANDS = {
  ...SCREEN_COMMANDS,
  BUZZER: { cmd: 'BUZZER', label: '蜂鸣器', icon: 'buzzer' },
  WAKE:   { cmd: 'WAKE',   label: '唤醒设备', icon: 'wake' },
}

// ======================== 任务配置 (freertos.c) ========================
const TASKS = [
  { name: 'touchGFX',      stack: '8192B',  priority: 'Normal',       desc: 'GUI 渲染' },
  { name: 'espRx',         stack: '8192B',  priority: 'AboveNormal',  desc: 'ESP32 RX' },
  { name: 'espTask',       stack: '16384B', priority: 'Normal',       desc: 'WiFi/时间/天气' },
  { name: 'asrpro',        stack: '8192B',  priority: 'Normal',       desc: '语音识别' },
  { name: 'aht20',         stack: '8192B',  priority: 'Normal',       desc: '温湿度采集' },
  { name: 'ld2410Task',    stack: '2048B',  priority: 'Normal',       desc: '雷达数据' },
  { name: 'supervisorTask',stack: '4096B',  priority: 'Normal',       desc: 'AI推理+OpenMV' },
  { name: 'bh1750',        stack: '8192B',  priority: 'Normal',       desc: '光照采集(按需)' },
  { name: 'backlight',     stack: '4096B',  priority: 'Normal',       desc: '背光PWM(按需)' },
]

// ======================== 固件版本信息 ========================
const FIRMWARE = {
  TOUCHGFX: '4.25.0',
  CUBE_AI: '2.2.0',
  HAL: 'STM32Cube FW_H7 V1.13.0',
  TOOLCHAIN: 'MDK-ARM V5.32',
  COMPILER: 'ARMCC V6',
}

// ======================== 主题颜色 ========================
const THEME = {
  PRIMARY: '#6366F1',         // 主色 - 靛蓝
  PRIMARY_DARK: '#4F46E5',
  SECONDARY: '#8B5CF6',       // 紫色
  ACCENT: '#06B6D4',          // 青色强调
  BG_DARK: '#0F172A',         // 深色背景
  BG_CARD: 'rgba(30, 41, 59, 0.8)', // 卡片背景
  BG_CARD_SOLID: '#1E293B',
  TEXT_PRIMARY: '#F1F5F9',
  TEXT_SECONDARY: '#94A3B8',
  TEXT_MUTED: '#64748B',
  SUCCESS: '#22C55E',
  WARNING: '#F59E0B',
  DANGER: '#EF4444',
  INFO: '#3B82F6',

  // 传感器卡片颜色
  SENSOR_TEMP: '#F59E0B',    // 温度 - 橙色
  SENSOR_HUMI: '#3B82F6',    // 湿度 - 蓝色
  SENSOR_LIGHT: '#FBBF24',   // 光照 - 黄色
  SENSOR_PRESENCE: '#22C55E',// 人员 - 绿色
  SENSOR_GAS: '#EF4444',     // 燃气 - 红色
}

module.exports = {
  DEVICE,
  DISPLAY,
  MCU,
  QSPI_FLASH,
  AI,
  FREERTOS,
  SENSORS,
  PROTOCOLS,
  WIFI,
  GPIO,
  SCREEN_COMMANDS,
  CONTROL_COMMANDS,
  TASKS,
  FIRMWARE,
  THEME,
}

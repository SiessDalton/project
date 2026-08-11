// ld2410.c - HLK-LD2410 毫米波雷达驱动
#include "ld2410.h"

static UART_HandleTypeDef *ld2410_huart;

// ---- 环形缓冲区 ----
static uint8_t           rx_ring_buf[LD2410_RX_BUF_SIZE];
static volatile uint16_t rx_head = 0;
static volatile uint16_t rx_tail = 0;
static volatile uint8_t  rx_byte;

// ---- 原始字节快照 (调试) ----
static uint8_t raw_snap[32];
static uint8_t raw_idx = 0;

static LD2410_Data_t radar_data = {0};

// ---- ASCII 模式: 滑动窗口匹配 "distance:" ----
static const uint8_t DIST_KEY[] = "distance:";
static uint8_t  key_idx   = 0;   // 匹配 "distance:" 的进度 (0~8 匹配中, 9=已匹配)
static uint8_t  num_buf[6];      // 暂存数字字符
static uint8_t  num_pos   = 0;   // 数字缓冲区位置
static uint8_t  dist_slot = 0;   // 0=等第1个距离, 1=已存第1个
static uint16_t dist_val[2];

osMutexId_t ld2410_uart_mutex;

/* ==================== 初始化 ==================== */

void LD2410_Init(UART_HandleTypeDef *huart)
{
    ld2410_huart = huart;
    rx_head  = 0;
    rx_tail  = 0;
    key_idx   = 0;
    num_pos   = 0;
    dist_slot = 0;
    memset(&radar_data, 0, sizeof(radar_data));

    const osMutexAttr_t mutex_attr = { .name = "ld2410_uart_mutex" };
    ld2410_uart_mutex = osMutexNew(&mutex_attr);

    HAL_UART_Receive_IT(huart, (uint8_t *)&rx_byte, 1);
}

/* ==================== 重新启动接收 ==================== */
void LD2410_StartReceive(void)
{
    HAL_UART_Receive_IT(ld2410_huart, (uint8_t *)&rx_byte, 1);
}

/* ==================== 发送命令 ==================== */
//命令发送函数
void LD2410_SendCommand(uint8_t *cmd, uint8_t len)
{
    // 拿锁，最多等 10ms
    if (osMutexAcquire(ld2410_uart_mutex, 10) == osOK)
    {
        // 安全发送
        HAL_UART_Transmit(ld2410_huart, cmd, len, 100);

        // 释放锁！！！必须写
        osMutexRelease(ld2410_uart_mutex);
    }
}

//进入配置模式
void LD2410_EnterConfigMode(void)
{
    uint8_t cmd[] = {LD2410_CMD_PREFIX1, LD2410_CMD_PREFIX2,
                     LD2410_CMD_PREFIX3, LD2410_CMD_PREFIX4,
                     LD2410_CMD_ENABLE_CONFIG};
    LD2410_SendCommand(cmd, sizeof(cmd));
}

void LD2410_ExitConfigMode(void)
{
    uint8_t cmd[] = {LD2410_CMD_PREFIX1, LD2410_CMD_PREFIX2,
                     LD2410_CMD_PREFIX3, LD2410_CMD_PREFIX4,
                     LD2410_CMD_EXIT_CONFIG};
    LD2410_SendCommand(cmd, sizeof(cmd));
}

void LD2410_ReadParams(void)
{
    uint8_t cmd[] = {LD2410_CMD_PREFIX1, LD2410_CMD_PREFIX2,
                     LD2410_CMD_PREFIX3, LD2410_CMD_PREFIX4,
                     LD2410_CMD_READ_PARAM};
    LD2410_SendCommand(cmd, sizeof(cmd));
}

/* ==================== 数字字符转 uint16 ==================== */
static uint16_t parse_digits(uint8_t *buf, uint8_t cnt)
{
    uint16_t v = 0;
    for (uint8_t i = 0; i < cnt; i++)
        v = v * 10 + (buf[i] - '0');
    return v;
}

/* ==================== 存储一个距离值 ==================== */
static void store_distance(uint16_t val)
{
    radar_data.line_hit++;
    radar_data.dist_hit++;

    dist_val[dist_slot] = val;
    dist_slot++;

    if (dist_slot >= 2)
    {
        radar_data.moving_target.target_exist = (dist_val[0] > 0) ? 1 : 0;
        radar_data.moving_target.distance     = dist_val[0];
        radar_data.moving_target.energy       = 0;
        radar_data.stationary_target.target_exist = (dist_val[1] > 0) ? 1 : 0;
        radar_data.stationary_target.distance     = dist_val[1];
        radar_data.stationary_target.energy       = 0;
        radar_data.motion_state = (dist_val[0] > 0 || dist_val[1] > 0) ? 1 : 0;
        radar_data.data_ready   = 1;
        radar_data.frame_count++;
        dist_slot = 0;
    }
}

/* ==================== 主循环处理 ==================== */
void LD2410_ProcessData(void)
{
    while (rx_head != rx_tail)
    {
        uint8_t byte = rx_ring_buf[rx_tail];
        rx_tail = (rx_tail + 1) % LD2410_RX_BUF_SIZE;

        // 匹配 "distance:" 关键字
        if (key_idx < 9)
        {
            if (byte == DIST_KEY[key_idx])
            {
                key_idx++;
                if (key_idx == 9)
                    num_pos = 0;  // 准备接收数字
            }
            else
            {
                key_idx = (byte == 'd') ? 1 : 0;
            }
        }
        else  // 已匹配 "distance:", 收集数字
        {
            if (byte >= '0' && byte <= '9')
            {
                if (num_pos < sizeof(num_buf))
                    num_buf[num_pos++] = byte;
            }
            else  // 非数字 = 数字结束
            {
                if (num_pos > 0)
                {
                    store_distance(parse_digits(num_buf, num_pos));
                    num_pos = 0;
                }
                key_idx = (byte == 'd') ? 1 : 0;
            }
        }
    }
}

LD2410_Data_t* LD2410_GetData(void)
{
    return &radar_data;
}

/* ==================== UART 中断回调 ==================== */

/**
 * @brief  USART6 接收回调 — 由统一 HAL_UART_RxCpltCallback 调用
 *         处理 LD2410 雷达数据
 */
void LD2410_RxCpltCallback(UART_HandleTypeDef *huart)
{
    uint16_t next = (rx_head + 1) % LD2410_RX_BUF_SIZE;
    if (next != rx_tail)
    {
        rx_ring_buf[rx_head] = rx_byte;
        rx_head = next;
        radar_data.byte_count++;
        raw_snap[raw_idx] = rx_byte;
        raw_idx = (raw_idx + 1) & 0x1F;
    }
    HAL_UART_Receive_IT(huart, (uint8_t *)&rx_byte, 1);
}

/* ==================== 原始字节快照 (调试) ==================== */
uint8_t LD2410_GetRawBytes(uint8_t *dst, uint8_t maxlen)
{
    uint8_t n = 0;
    uint8_t i = raw_idx;
    while (n < maxlen && n < 32)
    {
        dst[n++] = raw_snap[i];
        i = (i + 1) & 0x1F;
    }
    return n;
}

/* ==================== 工具函数 ==================== */
uint8_t* LD2410_U16ToStr(uint16_t num, uint8_t *buf)
{
    uint8_t i = 0, j, tmp[6];
    if (num == 0)
    {
        buf[i++] = '0';
    }
    else
    {
        j = 0;
        while (num > 0)
        {
            tmp[j++] = '0' + (num % 10);
            num /= 10;
        }
        while (j > 0) buf[i++] = tmp[--j];
    }
    buf[i] = '\0';
    return buf;
}

uint8_t* LD2410_U8ToHex(uint8_t val, uint8_t *buf)
{
    uint8_t hi = val >> 4;
    uint8_t lo = val & 0x0F;
    buf[0] = hi < 10 ? '0' + hi : 'A' + hi - 10;
    buf[1] = lo < 10 ? '0' + lo : 'A' + lo - 10;
    buf[2] = '\0';
    return buf;
}

void LD2410_ProcessTask(void *argument)
{
	GPIO_PinState last_io_state = GPIO_PIN_RESET;  // 记录上次IO状态
	uint32_t last_byte_count = 0;

	// 初始化 LD2410，使用 USART6 (PC6=TX, PC7=RX)
	LD2410_Init(&huart6);

	// 测试: 发送AT指令给LD2410看是否有响应
	// // uart_send("LD2410 Task Started\r\n");

	for(;;)
	{
		LD2410_ProcessData();
		LD2410_Data_t* data = LD2410_GetData();

		// ==================== 调试: 检查数据接收情况 ====================
		uint8_t raw_buf[32];
		uint8_t raw_len = LD2410_GetRawBytes(raw_buf, sizeof(raw_buf));

		// uart_send("========== LD2410 DEBUG ==========\r\n");
		// uart_send("Byte Count: %d (delta: %d)\r\n", data->byte_count, data->byte_count - last_byte_count);
		// uart_send("Frame Count: %d\r\n", data->frame_count);
		// uart_send("Dist Hit: %d\r\n", data->dist_hit);
		// uart_send("Key Idx: %d\r\n", key_idx);

		// 打印最近收到的原始字节 (HEX)
		// uart_send("Raw HEX: ");
		for(uint8_t i = 0; i < raw_len && i < 16; i++)
		{
			uint8_t hex[3];
			LD2410_U8ToHex(raw_buf[i], hex);
			// uart_send("%s ", hex);
		}
		// uart_send("\r\n");

		last_byte_count = data->byte_count;

		// ==================== 读取 LD2410_IO 电平 ====================
		GPIO_PinState io_state = HAL_GPIO_ReadPin(LD2410_IO_GPIO_Port, LD2410_IO_Pin);

		// ==================== 输出距离数据 ====================
		// uart_send("LD2410_IO:           %s\r\n", io_state == GPIO_PIN_SET ? "HIGH (有人)" : "LOW (无人)");
		// uart_send("Motion Target Exist: %d\r\n", data->moving_target.target_exist);
		// uart_send("Motion Distance:     %d cm\r\n", data->moving_target.distance);
		// uart_send("Static Target Exist: %d\r\n", data->stationary_target.target_exist);
		// uart_send("Static Distance:     %d cm\r\n", data->stationary_target.distance);
		// uart_send("Motion Status:       %d\r\n", data->motion_state);
		// uart_send("=================================\r\n\r\n");

		data->data_ready = 0;

		// 固定每1秒检测一次
		osDelay(1000);
	}
}

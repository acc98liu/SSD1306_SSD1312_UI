/*
 * port_stm32.c —— STM32F103 EasyUI 开发板的 port 移植胶水（仅此一个文件）
 *
 * 实现 ui_port.h 的两个函数：
 *   - I2C 写：HAL_I2C_Master_Transmit，一帧 = 控制字节 + 负载，一次发完。
 *     驱动单帧最大负载 = 一整行显存（UI_OLED_WIDTH 字节），静态缓冲
 *     1 + 128 字节足够；不要拆成两次 HAL 调用（中间的 STOP 会让帧语义
 *     变味，命令流尤其不允许）。
 *   - 按键：SW2 = PA9、SW3 = PA10，上拉输入、按下接地，读到 RESET 为按下。
 *
 * 本文件只有胶水，没有任何 CubeMX 生成的配置/启动代码：hi2c1 由你的
 * CubeMX 工程提供（MX_I2C1_Init 生成），这里只 extern 引用。
 * 接线与 CubeMX 设置见同目录 README.md。
 */
#include "stm32f1xx_hal.h"
#include "ui_port.h"
#include "ui_config.h"

extern I2C_HandleTypeDef hi2c1;          /* CubeMX 生成，I2C1 已重映射到 PB8/PB9 */

#define KEY1_GPIO_PORT  GPIOA            /* SW2 -> 库的键0 */
#define KEY1_GPIO_PIN   GPIO_PIN_9
#define KEY2_GPIO_PORT  GPIOA            /* SW3 -> 库的键1 */
#define KEY2_GPIO_PIN   GPIO_PIN_10

void ui_port_i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t len)
{
    static uint8_t frame[1 + UI_OLED_WIDTH];
    uint16_t i;

    if (len > UI_OLED_WIDTH) return;     /* 驱动不会发超长帧，防御性丢弃 */
    frame[0] = ctrl;
    for (i = 0; i < len; i++) frame[1 + i] = data[i];
    HAL_I2C_Master_Transmit(&hi2c1, (uint16_t)(addr7 << 1), frame,
                            (uint16_t)(len + 1), 100);
}

uint8_t ui_port_key_pressed(uint8_t idx)
{
    GPIO_PinState s = (idx == 0)
        ? HAL_GPIO_ReadPin(KEY1_GPIO_PORT, KEY1_GPIO_PIN)
        : HAL_GPIO_ReadPin(KEY2_GPIO_PORT, KEY2_GPIO_PIN);
    return (s == GPIO_PIN_RESET) ? 1 : 0;   /* 按下接地，RESET = 按下 */
}

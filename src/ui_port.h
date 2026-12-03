/*
 * ui_port.h —— 库与平台之间的唯一接口（移植到新平台只需实现这一个函数）
 *
 * 本库从 I2C 协议层出发：库负责生成 SSD1306/SSD1312 的命令流与数据流，
 * 不接触任何 MCU 的 IO/寄存器。平台侧（STM32 HAL、Arduino Wire、软件 I2C
 * 等）实现下面这一个写函数即可，库不包含任何平台头文件。
 *
 * 一次 ui_port_i2c_write 调用对应一帧完整的 I2C 传输：
 *   START -> 地址+W -> 控制字节 ctrl -> data[0..len-1] -> STOP
 * 其中 ctrl 为 SSD1306/1312 的控制字节：0x00 = 命令流，0x40 = 显存数据。
 * （若平台的 I2C 库自带寄存器地址参数，也可在实现内把 ctrl 作为首字节处理。）
 */
#ifndef UI_PORT_H
#define UI_PORT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void ui_port_i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* UI_PORT_H */

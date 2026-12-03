/*
 * ui_config.h —— 全部可配置项集中于此（改配置只动这个文件，或用编译器 -D 覆盖）
 *
 * 芯片说明：SSD1306 与 SSD1312 命令集基本一致，差异只在初始化参数：
 *   - COM 引脚配置（DAh）：1306 常用 0x12，1312 默认 0x10（数据手册 Table 2-3 Case 5）
 *   - 充电泵（8Dh）：1306 为 0x14 开启；1312 为模式选择 12h/52h/72h/92h
 *     （12h = 7.5V 输出，适配 VBAT 3.0~4.5V），10h 为关闭
 *   - IREF 选择（ADh，仅 1312 有）：第二字节 40h = 外部 IREF（复位默认，
 *     IREF 脚需接电阻），50h = 内部 IREF
 *   - 预充电（D9h）/ VCOMH（DBh）常用值不同
 * 方向（竖屏/横屏、上下左右翻转）由 OLED_SEG_REMAP / OLED_COM_REMAP 两条
 * 命令决定，同样在这里配置。
 */
#ifndef UI_CONFIG_H
#define UI_CONFIG_H

/* ---------- 芯片与面板 ---------- */
#define UI_CHIP_SSD1306   1
#define UI_CHIP_SSD1312   2

#ifndef UI_OLED_CHIP
#define UI_OLED_CHIP      UI_CHIP_SSD1312   /* 默认 1312：EasyUI 开发板实物 */
#endif

#ifndef UI_OLED_WIDTH
#define UI_OLED_WIDTH     128
#endif
#ifndef UI_OLED_HEIGHT
#define UI_OLED_HEIGHT    64                /* 64 或 32 */
#endif
#ifndef UI_OLED_ADDR
#define UI_OLED_ADDR      0x3C              /* I2C 7 位地址，另一档 0x3D */
#endif

/* ---------- 方向：0=正常，1=整体旋转 180° ---------- */
#ifndef UI_OLED_ROTATE180
#define UI_OLED_ROTATE180 0
#endif

/* ---------- 初始化参数（可按面板微调） ---------- */
#ifndef UI_OLED_CONTRAST
#if UI_OLED_CHIP == UI_CHIP_SSD1312
#define UI_OLED_CONTRAST  0x7F
#else
#define UI_OLED_CONTRAST  0xCF
#endif
#endif

#ifndef UI_SSD1312_PUMP_MODE
#define UI_SSD1312_PUMP_MODE  0x12          /* 7.5V；其它模式 0x52/0x72/0x92 */
#endif
#ifndef UI_SSD1312_IREF_BYTE
#define UI_SSD1312_IREF_BYTE  0x40          /* 0x40 外部 IREF / 0x50 内部 IREF */
#endif

/* ---------- 字库/位图读取方式 ----------
 * 默认普通解引用（STM32 / 主机 / 大多数平台适用）。平台侧也可在包含
 * 任何库头文件之前自行定义 OLED_MEM_READ / UI_FONT_STORAGE 覆盖。
 *
 * 唯一一处平台垫片（仅数据存放位置，不涉及任何外设/引脚/时钟等固件
 * 配置）：AVR 的常量表若放 SRAM 会吃掉 2 KB 内存的大半，必须放
 * Flash（PROGMEM）。垫片由编译器内置宏 __AVR__ 触发——因为 Arduino
 * 构建模型下，草图里的 #define 无法抵达独立编译的库源文件（实测：
 * arduino-cli 连 build_opt.h 也不注入库编译单元），靠外部注入在
 * Arduino 上不可靠。定义 UI_NO_AVR_SHIM 可关闭本垫片。 */
#if defined(__AVR__) && !defined(UI_NO_AVR_SHIM) && !defined(OLED_MEM_READ)
#  include <avr/pgmspace.h>
#  define OLED_MEM_READ(p)  pgm_read_byte(p)
#  define UI_FONT_STORAGE   PROGMEM
#endif

/* ---------- 调度（后续 ui_core 使用，先在此定版） ----------
 * 节拍 20 ms：定时中断（STM32 示例）或毫秒轮询（Arduino 示例）调用 ui_tick()，
 * 中断里只推进运动与按键扫描，禁止在中断里绘制/发送（I2C 阻塞）。 */
#ifndef UI_TICK_MS
#define UI_TICK_MS        20
#endif
#ifndef UI_KEY_LONG_MS
#define UI_KEY_LONG_MS    200               /* 长按阈值，200/20 = 10 个节拍 */
#endif
#ifndef UI_KEY_COUNT
#define UI_KEY_COUNT      2                 /* 按键数量（ui_key 用） */
#endif

/* ---------- 运动器默认增益（Q12 定点，Easy_UI 实测值） ---------- */
#ifndef UI_MOVER_KP
#define UI_MOVER_KP       1000
#endif
#ifndef UI_MOVER_KD
#define UI_MOVER_KD       60
#endif

#endif /* UI_CONFIG_H */

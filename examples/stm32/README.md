# STM32 示例（EasyUI 开发板）

目标板：STM32F103C8T6 + 裸 SSD1312 面板（128x64，I2C），双键。
本目录只有两个文件：`port_stm32.c`（移植胶水）和 `main_excerpt.c`
（粘进 CubeMX 工程 main.c 的集成片段），不含任何 CubeMX 生成代码。

> 说明：这块板的原理图/PCB 只是本示例的目标硬件参考，属于示例材料；
> 库本体（`src/`）不含任何 MCU 配置，与具体板子无关。

## 板上连接

| 信号 | 引脚 | 说明 |
|---|---|---|
| OLED SCL | PB8 | I2C1 重映射（默认 PB6/PB7 不用） |
| OLED SDA | PB9 | I2C1 重映射 |
| SW2（键0） | PA9 | 上拉输入，按键接地 |
| SW3（键1） | PA10 | 上拉输入，按键接地（PA9/PA10 与 USART1 复用，本板串口走 USART2 的 CH340，无冲突） |
| IREF 电阻 | 560 kΩ 外部 | 板上 R22 实物值 |

## 与库默认配置的对应

库默认就是给这块板调的，`src/ui_config.h` 不用改：

- `UI_OLED_CHIP` 默认 SSD1312；
- SSD1312 的 IREF 选择字节默认 0x40 = 外部 IREF，正对应板上 560 kΩ
  （数据手册公式：7.5 V 电荷泵下约 550 kΩ 得 10 µA，560 kΩ 约 9.8 µA）；
- 充电泵默认 0x12 = 7.5 V 模式，与板上电荷泵电容配置一致；
- I2C 地址默认 0x3C。

## CubeMX 设置清单

- **I2C1**：开启，Timing 选 Fast Mode 400 kHz；引脚在 Pinout 里把
  I2C1 设为 **Remap**（PB8/PB9），否则默认落在 PB6/PB7；
- **TIM2**：Clock Source = Internal Clock，开 Update 中断（NVIC 里勾
  TIM2 global interrupt）。目标周期 20 ms：72 MHz 时钟下
  Prescaler = 7199、Counter Period = 199（10 kHz / 200 = 50 Hz）；
- **GPIO**：PA9、PA10 设为 GPIO_Input，Pull = Pull-up；
- **SYS/RCC**：按板子实际（8 MHz 外部晶振 + PLL 到 72 MHz）；
- 生成代码后：把 `port_stm32.c` 加入工程编译，把 `main_excerpt.c`
  的三段粘进 main.c 的 USER CODE 区，并在外设初始化后调用
  `HAL_TIM_Base_Start_IT(&htim2)` 启动节拍（片段里已含）。

## 调度模型（一句话）

TIM2 中断每 20 ms 只调 `ui_tick()` 推进状态（扫键、运动器、事件
分发），绘制与 I2C 发送全部在主循环 `ui_render()` 完成——中断里
不做阻塞的 I2C 传输。

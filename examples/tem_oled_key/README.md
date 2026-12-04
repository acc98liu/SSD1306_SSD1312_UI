# 回归示例：Tem_OLED_Key on SSD1306_SSD1312_UI

把已发布的环境控制器工程 [Tem_OLED_Key](https://github.com/acc98liu/Tem_OLED_Key)
（V2）改造为本库应用，作为库的回归对照：页面、列表、弹窗、过渡、待机、
帧率设置的行为与原版逐项对应，传感器/控制逻辑（DHT11、PIR 10 秒保持、
蜂鸣器上升沿鸣叫、四路 LED 阈值控制）原样保留。

| 原工程（主程序内实现） | 本示例（库） |
|---|---|
| switchPage + TransMv 手工合成 | `ui_switch`（核心过渡） |
| drawList / listSetTargets / listTick | `ui_list_t`（菜单、设置各一） |
| POP_PARAM 参数弹窗 + adjustParam | `ui_value_popup_t`（四参数共用，按 curParam 分发） |
| POP_SENSORS 传感器弹窗 | `ui_check_popup_t` |
| standbySel + lastActMs 手工计时 | `ui_set_standby`（核心进出待机并吞键） |
| frameMs 帧调度 | `ui_set_idle_frame_ticks` |
| setup 里阻塞式 BootAnim() | 启动页 `tick` 节拍推进（时序参数不变） |
| Key_Tick + KeyState 分发 | `ui_tick` 扫键 + 页面/弹窗 `on_key` |

与原版的唯一实现差异（行为等价）：**开机动画**原版在 setup 里
阻塞跑完；本示例页面化、按 20 ms 节拍推进（时序参数不变）。

传输层与原版相同（A4/A5 软件 I2C 快速驱动），只是改写在 port 里。
注：曾试过用 Wire 硬件 I2C——其缓冲与对象多占约 200 B SRAM，
本应用在 2 KB 的 Uno 上超出上限（2059/2048），故回归示例保留
软件 I2C；Wire 写法见 arduino_uno 示例（它在 Uno 上占用 1736 B，
余量充足）。这正说明传输方式属于 port 层、与库无关。

动画绘制（线框方体、3D 双环、字幕幕布）在 `CubeAnim_lib.cpp`，
自原工程 CubeAnim.cpp 移植，仅把绘制调用换成库的 `oled_drv` API，
数学逐项一致——它们是**应用内容**，不属于库本体。

## 构建

- Arduino IDE / arduino-cli 均可；需要库 `DHT sensor library`
  与 `Adafruit Unified Sensor`（传感器用，与原工程相同）。
- 本库以 Arduino 库形式加入（库目录含 library.properties），
  或把本目录与库的 `src/` 一起放进草图目录。
- 芯片选择（SSD1306）：改库 `src/ui_config.h` 的 `UI_OLED_CHIP`
  默认值，或编译时加 `-DUI_OLED_CHIP=1`；AVR 字库 Flash 存放按
  ui_config.h 的说明启用（取消三行注释，或编译参数注入），
  详见 arduino_uno 示例 README。
- 编译验证（arduino-cli，arduino:avr 1.8.8，Uno）：本示例
  Flash 26,918 B（83%）、RAM 1,843 B（89%，余 205 B）；
  原版 V2 为 Flash 27,726 B、RAM 1,639 B（余 409 B）——库版
  多出的约 200 B 是每控件独立运动器与核心状态（原版为全局共享
  运动器），换取的是页面/控件的完全解耦。
- 接线与原工程完全一致，见原仓库 `docs/wiring.txt`。

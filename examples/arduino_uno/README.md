# Arduino Uno 示例

自带 port 实现的完整演示：图标页主页 → 列表页 → 参数弹窗 / 勾选弹窗，
30 秒无操作进入待机页。目标硬件为 Uno R3 + SSD1306 I2C 模块（128x64）。

## 接线

| 信号 | Uno 引脚 | 说明 |
|---|---|---|
| OLED SDA | A4 | Wire 硬件 I2C |
| OLED SCL | A5 | Wire 硬件 I2C |
| OLED VCC | 3.3V 或 5V | 按模块规格；地址默认 0x3C |
| 键0（KEY1） | D2 | 按键另一端接 GND，用内部上拉 |
| 键1（KEY2） | D9 | 按键另一端接 GND，用内部上拉 |

按键按下 = 引脚 LOW，port 里已归一化（按下返回 1）。

## 把库加进 Arduino IDE

1. 下载本仓库 zip（或 `git clone`），解压/改名为 `SSD1306_SSD1312_UI`，
   放到 Arduino 的 libraries 目录（Windows 一般是
   `Documents\Arduino\libraries\`），重启 IDE；
2. 打开本目录的 `arduino_uno.ino`，开发板选 Arduino Uno，编译上传。

## 配置说明（重要）

- 库的芯片默认为 SSD1312，本示例用 SSD1306 模块，需要改一处配置。
  草图里的 `#define` 只对 .ino 本身生效，改不到独立编译的库源文件
  （实测 arduino-cli 连 build_opt.h 也不会注入库的编译单元），所以
  芯片选择请二选一：
  1. 把库 `src/ui_config.h` 里的 `UI_OLED_CHIP` 默认值改为
     `UI_CHIP_SSD1306`（最简单，改一次即可）；
  2. 或编译时给库的编译单元加 `-DUI_OLED_CHIP=1`
     （arduino-cli：`--build-property "compiler.c.extra_flags=-DUI_OLED_CHIP=1"`
     与对应的 cpp 标志）。
- AVR 上字库必须放 Flash（PROGMEM），否则 2 KB 字库会占掉 Uno
  一半以上的 SRAM（实测回归示例未启用时 RAM 占用 202% 无法
  链接）。启用方法：打开库的 `src/ui_config.h`，按其中"字库/
  位图读取方式"一节的说明，取消那三行注释（pgmspace 头文件 +
  OLED_MEM_READ + UI_FONT_STORAGE）；或等效地用编译参数
  `-include avr/pgmspace.h -DOLED_MEM_READ=pgm_read_byte
  -DUI_FONT_STORAGE=PROGMEM` 注入（本仓库的示例已按此法在
  arduino-cli 下编译验证）。
- I2C 地址不是 0x3C 时，同样改 `ui_config.h` 的 `UI_OLED_ADDR`。

## 演示内容与键位

- 主页：4 个图标横排（Home / Temp / Light / Set，示例自带 16x16 位图）
- 列表页：5 项（Level / Switches / Font / Frame / About）
- Level 项开参数弹窗（LOW / MID / HIGH，切换时数值横向滑动）
- Switches 项开勾选弹窗（Lamp / Fan / Alarm 三个开关）
- 30 秒无操作进待机页，任意键返回原页面

| 操作 | 键0（D2） | 键1（D9） |
|---|---|---|
| 单击 | 上 / 左移 | 下 / 右移 |
| 长按 | 返回 / 关弹窗 | 确认 / 开弹窗 / 切换开关 |

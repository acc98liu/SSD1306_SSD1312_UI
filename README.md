# SSD1306_SSD1312_UI

> 📦 本工程已收录进 OLED 工程合集 [EasyUI_OLED](https://github.com/acc98liu/EasyUI_OLED/tree/main/library-ssd1306-ssd1312-ui)（STM32 原型 + Arduino 移植 + 纯 C 库一棵树）；本仓库保留原始历史。

纯 C 的 SSD1306 / SSD1312 OLED 界面动画库：协议层驱动 + PD 运动器 +
注册式页面管理器 + 控件（图标页 / 列表页 / 参数弹窗 / 选择弹窗）+ 按键扫描。

设计来源：STM32 Easy_UI 界面框架与 Tem_OLED_Key（Arduino Uno 环境控制器）
两代工程的实测沉淀——运动手感、弹窗滑动、页面过渡的逻辑保持一致，
底层重做为平台无关的协议层实现。

## 设计要点

- **协议层起步**：库只生成 I2C 命令/数据流，不接触 MCU 的 IO 与寄存器。
  平台只需实现一个函数（见 `src/ui_port.h`）：
  `ui_port_i2c_write(addr7, ctrl, data, len)`，STM32 HAL、Arduino Wire、
  软件 I2C 均可。
- **双芯片一张配置**：1306 与 1312 的差异只有初始化参数（COM 配置、
  充电泵模式、IREF 选择、预充电/VCOMH），全部集中在 `src/ui_config.h`；
  方向（SEG/COM 重映射）也在配置内。
- **窗口更新**：绘制时标记脏页的脏列区间，刷新只发脏区——单个像素
  变化只发 1 字节，而不是整帧 1 KB。
- **调度分工**：20 ms 定时节拍 `ui_tick()` 只推进运动器与按键扫描
  （定时中断里调用），绘制与发送在主循环 `ui_render()` 完成；
  动画期间自动满帧、静止时按设定帧率（Tem_OLED_Key V2 的实测结论）。
- **裁剪绘制**：驱动层提供按列裁剪的文字绘制，滑动文字绝不穿出容器。

## 结构

```
src/
├── ui_config.h    全部配置：芯片/分辨率/地址/方向/初始化参数/节拍
├── ui_port.h      平台接口（唯一需要移植实现的函数）
├── oled_drv.h/.c  协议层驱动：初始化、显存、图元、圆角区域、裁剪文字、窗口更新
├── oled_font.h/.c 字体描述符 + 内置 ASCII 6x8/8x16（汉字由应用外挂）
├── ui_anim.*      运动器（二维 PD + 一维 P，Q12 定点）
├── ui_key.*       按键扫描（单击/长按事件，读键走 port）
├── ui_core.*      页面管理器：注册式页面、过渡合成、弹窗框架、待机
└── ui_widgets.*   图标页/列表页/参数弹窗/勾选弹窗/提示框
examples/
├── arduino_uno/   Wire + millis 轮询节拍示例
├── stm32/         HAL I2C + 定时器中断节拍示例
└── tem_oled_key/  回归示例：Tem_OLED_Key 改造为用库应用
tests/             主机端桩测试（假 port 捕获字节流做断言）
```

## 状态

步①（驱动层）②（运动器+按键）③（页面管理+全部控件）④（双平台示例 + Tem_OLED_Key 回归改造）已全部完成：主机测试三组全过，回归示例与 V2 原版均在 arduino-cli（Uno）下编译通过（见 examples/tem_oled_key/README 的体积对照）。
两种芯片的初始化字节流、窗口更新数据量、裁剪文字边界均有断言覆盖。
后续步骤按 README 结构推进，最后以 Tem_OLED_Key 改造为用库应用做回归对照。

## 致谢

- 字模数据与基础图元承自江协科技 OLED 驱动 V2.0；UI 运动/列表/对话框
  设计来自 Easy_UI（STM32 版）
- SSD1312 初始化参数按 Solomon Systech《SSD1312 Rev 1.0》数据手册核对

## License

MIT

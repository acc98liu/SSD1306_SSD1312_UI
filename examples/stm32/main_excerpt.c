/*
 * main_excerpt.c —— 集成片段（不是完整 main.c）
 *
 * 把下面三段分别粘进 CubeMX 生成的 main.c 对应 USER CODE 区：
 *   1) 定时器中断回调 HAL_TIM_PeriodElapsedCallback（整段粘贴）
 *   2) main() 里外设初始化之后、while(1) 之前的库初始化（4 行）
 *   3) while(1) 里只留一行 ui_render()
 * port_stm32.c 直接加入工程编译。前提：TIM2 已按 20 ms 周期开中断
 * （设置清单见同目录 README.md）。
 *
 * ================================================================
 *   定时中断里只推进 ui_tick（扫键 / 运动器 / 事件分发），
 *   绝不在中断里绘制或发送 I2C；
 *   绘制在主循环 ui_render() 完成。
 * ================================================================
 */
#include "main.h"          /* CubeMX 伞头文件：HAL、hi2c1/htim2 声明都在里面 */
#include "oled_drv.h"
#include "ui_core.h"
#include "ui_widgets.h"

extern TIM_HandleTypeDef htim2;

/* ---------- 演示用的一个静态页面（换成你自己的页面/控件即可） ---------- */
static void demo_draw(void)
{
    oled_show_string(0, 0, "EasyUI board", &oled_font_8x16);
    oled_show_string(0, 24, "SSD1312 + F103", &oled_font_6x8);
}
static const ui_page_t demo_page = { demo_draw, 0, 0, 0 };

/* ---------- 1) 中断回调：20 ms 一拍，只推进，不绘制 ---------- */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2) {
        ui_tick();
    }
}

/* ---------- 2) main() 里，MX_I2C1_Init() / MX_TIM2_Init() 之后 ---------- */
#if 0
    oled_init();                          /* 发初始化命令流 + 清屏 */
    ui_key_init();
    ui_init(&demo_page);
    HAL_TIM_Base_Start_IT(&htim2);        /* 启动 20 ms 节拍中断 */
#endif

/* ---------- 3) while(1) 里 ---------- */
#if 0
    while (1) {
        ui_render();                      /* 绘制 + 窗口更新发送都在这里 */
    }
#endif

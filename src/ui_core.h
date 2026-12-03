/*
 * ui_core.h —— 页面管理器与调度核心（纯 C）
 *
 * 页面 = 回调结构体（注册式）：draw 只绘制不发送；tick 在节拍里推进
 * 本页运动器并返回是否仍在动画；on_key 收按键事件；enter 在切页开始
 * 时调用（可在此把本页运动器 snap 到当前状态）。
 *
 * 调度模型（Tem_OLED_Key V2 实测结论）：
 *   ui_tick()  每 20 ms 调一次（STM32：定时中断里；Arduino：millis
 *              轮询）。只做：扫键、分发事件、推进过渡/弹窗/本页运动器。
 *              —— 中断里绝不绘制、绝不发 I2C。
 *   ui_render() 主循环里反复调。动画期间每拍都绘一帧；静止时按
 *              ui_set_idle_frame_ticks() 的间隔绘（应用的 Frame 设置）。
 *
 * 页面过渡：单段无缝滑动——旧页向下退出、新页紧贴其上方跟随，
 * 两页同帧合成（oled_set_y_offset）后一次发送，交界带 2 px 分割线；
 * 过渡期间按键不分发。
 *
 * 弹窗：核心持有滑入/滑出状态机与边框绘制（清黑底 + 1 px 圆角边框，
 * V2 的高速画法），内容由 ui_widgets 的控件或应用回调绘制。
 *
 * 待机：ui_set_standby() 设定待机页与无操作超时（节拍数）；超时自动
 * 切入待机页，待机中任意按键切回原页并吞掉该事件。0 = 关闭待机。
 */
#ifndef UI_CORE_H
#define UI_CORE_H

#include <stdint.h>
#include "ui_config.h"
#include "ui_key.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void    (*draw)(void);                            /* 只绘制（不清屏、不发送） */
    uint8_t (*tick)(void);                            /* 推进本页运动器；1=仍在动画，可为 NULL */
    void    (*on_key)(uint8_t key, ui_key_event_t ev);/* 可为 NULL */
    void    (*enter)(void);                           /* 切入本页时（过渡开始）调用，可为 NULL */
} ui_page_t;

typedef struct {
    uint8_t w, h;                                     /* 弹窗尺寸（像素） */
    void    (*draw)(int16_t x, int16_t y);            /* 在边框内绘制内容 */
    uint8_t (*tick)(void);                            /* 推进内容运动器；1=仍在动画，可为 NULL */
    void    (*on_key)(uint8_t key, ui_key_event_t ev);/* 可为 NULL（则按键被吞） */
} ui_popup_t;

/* 生命周期（ui_init 内部会调 ui_key_init，应用无需另行初始化按键） */
void ui_init(const ui_page_t *first_page);
void ui_tick(void);
void ui_render(void);

/* 页面 */
void             ui_switch(const ui_page_t *page);    /* 同页/过渡中调用无效 */
const ui_page_t *ui_current(void);
uint8_t          ui_animating(void);                  /* 过渡/弹窗/本页任一在动 */

/* 帧调度 */
void    ui_set_idle_frame_ticks(uint8_t ticks);       /* 静止时每 N 拍绘一帧，默认 1 */
void    ui_activity(void);                            /* 应用侧重置待机计时（如改了设置） */

/* 弹窗 */
void    ui_popup_open(const ui_popup_t *pop);
void    ui_popup_close(void);
uint8_t ui_popup_active(void);

/* 待机 */
void ui_set_standby(const ui_page_t *page, uint16_t timeout_ticks);

#ifdef __cplusplus
}
#endif

#endif /* UI_CORE_H */

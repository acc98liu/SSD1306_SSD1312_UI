/*
 * oled_drv.h —— SSD1306/SSD1312 协议层驱动（纯 C，不含平台 IO）
 *
 * 模型：全部绘制先落显存（帧缓冲），oled_update() 把"脏"页的脏列区间
 * 经 ui_port_i2c_write 发出（窗口更新）；oled_update_all() 强制全屏发送。
 * 坐标系：原点在左上，X 向右，Y 向下；所有图元带边界裁剪，可传负坐标。
 *
 * oled_set_y_offset() 是页面过渡合成的机制：其后所有图元的 Y 坐标整体
 * 平移该偏移（可为负），上层 ui_core 用它把新旧两页同帧合成后一次发送。
 */
#ifndef OLED_DRV_H
#define OLED_DRV_H

#include <stdint.h>
#include "ui_config.h"
#include "oled_font.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OLED_PAGES   (UI_OLED_HEIGHT / 8)

/* 初始化：按 ui_config 选定的芯片发送初始化命令流，清屏并全屏刷新一次 */
void oled_init(void);

/* 显存访问（高级控件可直接写缓冲，写后须调 oled_dirty_page 标记） */
uint8_t *oled_buffer(void);                                  /* [PAGES][WIDTH] 行主序 */
void oled_dirty_all(void);
void oled_dirty_page(uint8_t page, uint8_t col0, uint8_t col1);

/* 发送：窗口更新（只发脏区）/ 全屏更新 */
void oled_update(void);
void oled_update_all(void);

/* 页面过渡合成偏移（默认 0） */
void oled_set_y_offset(int16_t off);

/* 基本图元（只改显存，不发送） */
void oled_clear(void);
void oled_draw_point(int16_t x, int16_t y);
uint8_t oled_get_point(int16_t x, int16_t y);
void oled_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void oled_draw_image(int16_t x, int16_t y, uint8_t w, uint8_t h, const uint8_t *img);

/* 圆角区域：行式快速实现（逐行收边），radius 为圆角半径（像素） */
void oled_clear_area(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t radius);
void oled_reverse_area(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t radius);
void oled_fill_area(int16_t x, int16_t y, uint8_t w, uint8_t h);   /* 实心填充（滚动条等） */

/* 文字：普通绘制（先清底再叠字模，与原驱动 ShowImage 行为一致） */
void oled_show_char(int16_t x, int16_t y, char ch, const oled_font_t *font);
void oled_show_string(int16_t x, int16_t y, const char *str, const oled_font_t *font);

/* 裁剪文字：在 [clip_x0, clip_x1] 列区间内逐像素绘制（不先清底，叠加绘制），
 * 供弹窗/列表的横向滑动文字使用——滑出区间的像素绝不写出裁剪框。 */
void oled_draw_text_clipped(int16_t x, int16_t y, const char *str,
                            const oled_font_t *font, int16_t clip_x0, int16_t clip_x1);

#ifdef __cplusplus
}
#endif

#endif /* OLED_DRV_H */

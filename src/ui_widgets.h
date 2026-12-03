/*
 * ui_widgets.h —— 控件：列表页 / 图标页 / 参数弹窗 / 勾选弹窗 / 提示框
 *
 * 行为与 Tem_OLED_Key V2（及 STM32 Easy_UI）逐项对应，数据经回调向
 * 应用取（item_text/value_text），控件不持有业务状态。
 *
 * 两键设备的通用键位约定（与应用一致，控件内部采用）：
 *   键0 单击=上/左，键1 单击=下/右，键1 长按=确认/切换，键0 长按=返回；
 *   弹窗内：键0 长按=关闭弹窗。
 * 四键设备可在应用层自行映射后调用各控件的 move/adjust 函数。
 */
#ifndef UI_WIDGETS_H
#define UI_WIDGETS_H

#include <stdint.h>
#include "ui_config.h"
#include "ui_core.h"
#include "ui_anim.h"
#include "oled_font.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================= 列表页 =================
 * 行高：字体 16 高时 16，8 高时 12（应用实测值）；可传 line_h 覆盖。
 * 光标：圆角反色条，宽随选中项文字长度平滑变化；右侧带滚动条。 */
typedef void (*ui_item_text_fn)(uint8_t idx, char *buf, uint8_t n);

typedef struct {
    const oled_font_t *font;
    ui_item_text_fn    item_text;
    uint8_t            count;
    uint8_t            line_h;
    int8_t             sel;
    ui_mover_t         str_pos;   /* 列表整体 Y 偏移 */
    ui_mover_t         cur_y;     /* 光标 Y（列表坐标） */
    ui_mover_t         cur_w;     /* 光标宽 */
    ui_pbar_t          bar;       /* 右侧滚动条 */
} ui_list_t;

void    ui_list_init(ui_list_t *l, const oled_font_t *font, uint8_t count,
                     ui_item_text_fn item_text, uint8_t line_h /* 0=自动 */);
void    ui_list_snap(ui_list_t *l);                 /* 运动器直接到位（进页面时） */
uint8_t ui_list_tick(ui_list_t *l);                 /* 1=仍在动画 */
void    ui_list_draw(ui_list_t *l);
void    ui_list_move(ui_list_t *l, int8_t dir);     /* 选择项 ±1（钳制不回绕） */
uint8_t ui_list_key(ui_list_t *l, uint8_t key, ui_key_event_t ev); /* 1=已消费（仅上下移） */

/* ================= 图标页（第一层） =================
 * 单行横排：图标 + 下方名称，选中框为圆角边框；整行由运动器平滑
 * 滚动使选中项居中。图标位图为页打包格式（同字模），尺寸 icon_w×icon_h。 */
typedef struct {
    const uint8_t * const *icons;
    const char * const    *names;
    uint8_t            count;
    uint8_t            icon_w, icon_h;
    const oled_font_t *name_font;
    int8_t             sel;
    ui_mover_t         scroll;    /* 整行 X 偏移 */
    ui_mover_t         cur;       /* 选中框 X */
} ui_icons_t;

void    ui_icons_init(ui_icons_t *g, const uint8_t * const *icons,
                      const char * const *names, uint8_t count,
                      uint8_t icon_w, uint8_t icon_h, const oled_font_t *name_font);
void    ui_icons_snap(ui_icons_t *g);
uint8_t ui_icons_tick(ui_icons_t *g);
void    ui_icons_draw(ui_icons_t *g);
void    ui_icons_move(ui_icons_t *g, int8_t dir);
uint8_t ui_icons_key(ui_icons_t *g, uint8_t key, ui_key_event_t ev);

/* ================= 参数弹窗 =================
 * 名称（6x8 居中）+ 值（大字体居中）；切换时旧值滑出、新值滑入，
 * 逐列裁剪绝不穿出边框（V2 弹窗的核心动画）。尺寸默认 104×34。 */
typedef void (*ui_value_text_fn)(char *buf, uint8_t n);
typedef void (*ui_adjust_fn)(int8_t dir);

typedef struct {
    const char       *name;
    ui_value_text_fn  value_text;
    ui_adjust_fn      adjust;
    const oled_font_t *name_font;   /* 默认 6x8 */
    const oled_font_t *value_font;  /* 默认 8x16 */
    ui_popup_t        pop;          /* w/h 可在 open 前改 */
    ui_mover_t        slide;        /* 值滑动 X */
    char              old_val[20];
    int8_t            dir;
} ui_value_popup_t;

void ui_value_popup_init(ui_value_popup_t *p, const char *name,
                         ui_value_text_fn value_text, ui_adjust_fn adjust);
void ui_value_popup_open(ui_value_popup_t *p);

/* ================= 勾选弹窗 =================
 * 标题 + 开关列表（如传感器使能）：单击上下移、键1 长按切换、
 * 光标 Y 由运动器平滑滑动。尺寸默认 104×56，行高 10（6x8 字体）。 */
typedef void (*ui_toggle_fn)(uint8_t idx);

typedef struct {
    const char       *title;
    ui_item_text_fn   item_text;
    ui_toggle_fn      toggle;
    uint8_t           count;
    uint8_t           sel;
    ui_popup_t        pop;
    ui_mover_t        cur;          /* 光标 Y（行单位偏移，像素） */
} ui_check_popup_t;

void ui_check_popup_init(ui_check_popup_t *p, const char *title, uint8_t count,
                         ui_item_text_fn item_text, ui_toggle_fn toggle);
void ui_check_popup_open(ui_check_popup_t *p);

/* ================= 提示框 =================
 * 一至两行文字居中，任意单击关闭。尺寸默认 104×34。 */
typedef struct {
    const char *line1;
    const char *line2;              /* 可为 NULL */
    const oled_font_t *font;        /* 默认 6x8 */
    ui_popup_t pop;
} ui_msgbox_t;

void ui_msgbox_init(ui_msgbox_t *m, const char *line1, const char *line2);
void ui_msgbox_open(ui_msgbox_t *m);

#ifdef __cplusplus
}
#endif

#endif /* UI_WIDGETS_H */

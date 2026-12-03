/*
 * ui_widgets.c —— 控件实现（行为对照 Tem_OLED_Key V2 / Easy_UI 原版）
 */
#include <string.h>
#include "ui_widgets.h"
#include "oled_drv.h"

#define TXT_BUF 24

static void draw_text_centered(int16_t cx, int16_t y, const char *s, const oled_font_t *f)
{
    int16_t w = (int16_t)(strlen(s) * f->w);
    oled_show_string((int16_t)(cx - w / 2), y, s, f);
}

/* ================= 列表 ================= */
static uint8_t list_vis(const ui_list_t *l)
{
    uint8_t v = (uint8_t)(UI_OLED_HEIGHT / l->line_h);
    return (v < l->count) ? v : l->count;
}

static void list_targets(ui_list_t *l)
{
    uint8_t vis = list_vis(l);
    int16_t list_y = 0;
    char buf[TXT_BUF];
    if (l->sel >= (int8_t)l->count) l->sel = (int8_t)(l->count - 1);
    if (l->sel < 0) l->sel = 0;
    if (l->count > vis) {
        /* 滚动钳制：over ∈ [0, count-vis]（旧公式在 count<2*vis-1 时
         * 会算出正偏移使列表下移留白，V2 已修正，此处保持修正版） */
        int16_t over = (int16_t)l->sel - (vis - 1);
        int16_t max_over = (int16_t)(l->count - vis);
        if (over < 0) over = 0;
        if (over > max_over) over = max_over;
        list_y = (int16_t)(-l->line_h * over);
    }
    ui_mover_set(&l->str_pos, 0, list_y);
    ui_mover_set(&l->cur_y, 0, (int16_t)(l->sel * l->line_h));
    l->item_text((uint8_t)l->sel, buf, TXT_BUF);
    ui_mover_set(&l->cur_w, 0, (int16_t)(strlen(buf) * l->font->w + 6));
    ui_pbar_set_ratio(&l->bar, (uint16_t)l->sel, l->count);
}

void ui_list_init(ui_list_t *l, const oled_font_t *font, uint8_t count,
                  ui_item_text_fn item_text, uint8_t line_h)
{
    l->font = font;
    l->item_text = item_text;
    l->count = count;
    l->line_h = line_h ? line_h : (uint8_t)(font->h >= 16 ? font->h : font->h + 4);
    l->sel = 0;
    ui_mover_init(&l->str_pos, 0, 0);
    ui_mover_init(&l->cur_y, 0, 0);
    ui_mover_init(&l->cur_w, 0, 0);
    ui_pbar_init(&l->bar, (int16_t)UI_MOVER_KP, UI_OLED_HEIGHT);
    ui_list_snap(l);
}

void ui_list_snap(ui_list_t *l)
{
    list_targets(l);
    ui_mover_place(&l->str_pos, 0, l->str_pos.y_tar);
    ui_mover_place(&l->cur_y, 0, l->cur_y.y_tar);
    ui_mover_place(&l->cur_w, 0, l->cur_w.x_tar);
    l->bar.current = l->bar.target;
}

uint8_t ui_list_tick(ui_list_t *l)
{
    uint8_t a = 0;
    list_targets(l);
    a |= ui_mover_run(&l->str_pos);
    a |= ui_mover_run(&l->cur_y);
    a |= ui_mover_run(&l->cur_w);
    a |= ui_pbar_run(&l->bar);
    return a;
}

void ui_list_draw(ui_list_t *l)
{
    char buf[TXT_BUF];
    int16_t base_y, cy, cw;
    uint8_t i;
    ui_mover_get(&l->str_pos, 0, &base_y);
    ui_mover_get(&l->cur_y, 0, &cy);
    ui_mover_get(&l->cur_w, &cw, 0);
    for (i = 0; i < l->count; i++) {
        int16_t y = (int16_t)(base_y + i * l->line_h);
        if (y <= -l->line_h || y >= UI_OLED_HEIGHT) continue;
        l->item_text(i, buf, TXT_BUF);
        oled_show_string(1, (int16_t)(y + (l->line_h - l->font->h) / 2), buf, l->font);
    }
    oled_reverse_area(0, (int16_t)(base_y + cy + (l->line_h - l->font->h) / 2 - 1),
                      (uint8_t)cw, (uint8_t)(l->font->h + 2), 2);
    oled_draw_line((int16_t)(UI_OLED_WIDTH - 1), 0,
                   (int16_t)(UI_OLED_WIDTH - 1), (int16_t)(UI_OLED_HEIGHT - 1));
    if (l->bar.current > 0)
        oled_fill_area((int16_t)(UI_OLED_WIDTH - 5), 0, 3, (uint8_t)l->bar.current);
}

void ui_list_move(ui_list_t *l, int8_t dir)
{
    int8_t s = (int8_t)(l->sel + dir);
    if (s < 0) s = 0;
    if (s >= (int8_t)l->count) s = (int8_t)(l->count - 1);
    l->sel = s;
}

uint8_t ui_list_key(ui_list_t *l, uint8_t key, ui_key_event_t ev)
{
    if (ev != UI_KEY_CLICK) return 0;
    if (key == 0) { ui_list_move(l, -1); return 1; }
    if (key == 1) { ui_list_move(l, +1); return 1; }
    return 0;
}

/* ================= 图标页 ================= */
#define ICON_GAP 12

static int16_t icons_cell_w(const ui_icons_t *g) { return (int16_t)(g->icon_w + ICON_GAP); }

static void icons_targets(ui_icons_t *g)
{
    int16_t cell = icons_cell_w(g);
    /* 选中项居中：整行偏移 = 屏中 - (选中项中心) */
    int16_t sel_cx = (int16_t)(g->sel * cell + cell / 2);
    ui_mover_set(&g->scroll, (int16_t)(UI_OLED_WIDTH / 2 - sel_cx), 0);
    ui_mover_set(&g->cur, (int16_t)(g->sel * cell), 0);
}

void ui_icons_init(ui_icons_t *g, const uint8_t * const *icons,
                   const char * const *names, uint8_t count,
                   uint8_t icon_w, uint8_t icon_h, const oled_font_t *name_font)
{
    g->icons = icons; g->names = names; g->count = count;
    g->icon_w = icon_w; g->icon_h = icon_h;
    g->name_font = name_font ? name_font : &oled_font_6x8;
    g->sel = 0;
    ui_mover_init(&g->scroll, 0, 0);
    ui_mover_init(&g->cur, 0, 0);
    ui_icons_snap(g);
}

void ui_icons_snap(ui_icons_t *g)
{
    icons_targets(g);
    ui_mover_place(&g->scroll, g->scroll.x_tar, 0);
    ui_mover_place(&g->cur, g->cur.x_tar, 0);
}

uint8_t ui_icons_tick(ui_icons_t *g)
{
    uint8_t a = 0;
    icons_targets(g);
    a |= ui_mover_run(&g->scroll);
    a |= ui_mover_run(&g->cur);
    return a;
}

void ui_icons_draw(ui_icons_t *g)
{
    int16_t off, curx;
    int16_t cell = icons_cell_w(g);
    int16_t total_h = (int16_t)(g->icon_h + 2 + g->name_font->h);
    int16_t top = (int16_t)((UI_OLED_HEIGHT - total_h) / 2);
    uint8_t i;
    ui_mover_get(&g->scroll, &off, 0);
    ui_mover_get(&g->cur, &curx, 0);
    for (i = 0; i < g->count; i++) {
        int16_t cx = (int16_t)(off + i * cell + ICON_GAP / 2);
        if (cx + g->icon_w < 0 || cx >= UI_OLED_WIDTH) continue;
        oled_draw_image(cx, top, g->icon_w, g->icon_h, g->icons[i]);
        if (g->names && g->names[i])
            draw_text_centered((int16_t)(cx + g->icon_w / 2),
                               (int16_t)(top + g->icon_h + 2), g->names[i], g->name_font);
    }
    /* 选中框：圆角边框（四线 + 四角点，同弹窗边框画法） */
    {
        int16_t bx = (int16_t)(off + curx + ICON_GAP / 2 - 2);
        int16_t by = (int16_t)(top - 2);
        int16_t bw = (int16_t)(g->icon_w + 4);
        int16_t bh = (int16_t)(g->icon_h + 4);
        oled_draw_line((int16_t)(bx + 1), by, (int16_t)(bx + bw - 2), by);
        oled_draw_line((int16_t)(bx + 1), (int16_t)(by + bh - 1), (int16_t)(bx + bw - 2), (int16_t)(by + bh - 1));
        oled_draw_line(bx, (int16_t)(by + 1), bx, (int16_t)(by + bh - 2));
        oled_draw_line((int16_t)(bx + bw - 1), (int16_t)(by + 1), (int16_t)(bx + bw - 1), (int16_t)(by + bh - 2));
    }
}

void ui_icons_move(ui_icons_t *g, int8_t dir)
{
    int8_t s = (int8_t)(g->sel + dir);
    if (s < 0) s = 0;
    if (s >= (int8_t)g->count) s = (int8_t)(g->count - 1);
    g->sel = s;
}

uint8_t ui_icons_key(ui_icons_t *g, uint8_t key, ui_key_event_t ev)
{
    if (ev != UI_KEY_CLICK) return 0;
    if (key == 0) { ui_icons_move(g, -1); return 1; }
    if (key == 1) { ui_icons_move(g, +1); return 1; }
    return 0;
}

/* ================= 参数弹窗 ================= */
static ui_value_popup_t *vp_active;

static void vp_draw(int16_t x, int16_t y)
{
    ui_value_popup_t *p = vp_active;
    char buf[TXT_BUF];
    int16_t dx;
    if (!p) return;
    draw_text_centered((int16_t)(x + p->pop.w / 2), (int16_t)(y + 4), p->name, p->name_font);
    p->value_text(buf, TXT_BUF);
    ui_mover_get(&p->slide, &dx, 0);
    if (p->old_val[0] && dx != 0) {
        int16_t dist = (int16_t)(p->pop.w - 20);
        int16_t cx = (int16_t)(x + p->pop.w / 2);
        int16_t clip0 = (int16_t)(x + 2), clip1 = (int16_t)(x + p->pop.w - 3);
        int16_t wnew = (int16_t)(strlen(buf) * p->value_font->w);
        int16_t wold = (int16_t)(strlen(p->old_val) * p->value_font->w);
        oled_draw_text_clipped((int16_t)(cx - wold / 2 + dx - p->dir * dist),
                               (int16_t)(y + 14), p->old_val, p->value_font, clip0, clip1);
        oled_draw_text_clipped((int16_t)(cx - wnew / 2 + dx),
                               (int16_t)(y + 14), buf, p->value_font, clip0, clip1);
    } else {
        draw_text_centered((int16_t)(x + p->pop.w / 2), (int16_t)(y + 14), buf, p->value_font);
    }
}

static uint8_t vp_tick(void)
{
    ui_value_popup_t *p = vp_active;
    uint8_t a;
    if (!p) return 0;
    a = ui_mover_run(&p->slide);
    if (p->slide.x_now == 0) p->old_val[0] = '\0';
    return a;
}

static void vp_slide(ui_value_popup_t *p, int8_t dir)
{
    p->value_text(p->old_val, sizeof(p->old_val));   /* 先存旧值再改 */
    p->dir = dir;
    p->adjust(dir);
    ui_mover_init_gains(&p->slide, (int16_t)(dir * (p->pop.w - 20)), 0,
                        (int16_t)(UI_MOVER_KP * 2), (int16_t)UI_MOVER_KD);
    ui_mover_set(&p->slide, 0, 0);
}

static void vp_key(uint8_t key, ui_key_event_t ev)
{
    ui_value_popup_t *p = vp_active;
    if (!p) return;
    if (key == 0 && ev == UI_KEY_LONG) { ui_popup_close(); return; }
    if (ev != UI_KEY_CLICK) return;
    if (key == 0) vp_slide(p, -1);
    else if (key == 1) vp_slide(p, +1);
}

void ui_value_popup_init(ui_value_popup_t *p, const char *name,
                         ui_value_text_fn value_text, ui_adjust_fn adjust)
{
    p->name = name;
    p->value_text = value_text;
    p->adjust = adjust;
    p->name_font = &oled_font_6x8;
    p->value_font = &oled_font_8x16;
    p->pop.w = 104; p->pop.h = 34;
    p->pop.draw = vp_draw;
    p->pop.tick = vp_tick;
    p->pop.on_key = vp_key;
    p->old_val[0] = '\0';
    ui_mover_init(&p->slide, 0, 0);
}

void ui_value_popup_open(ui_value_popup_t *p)
{
    vp_active = p;
    p->old_val[0] = '\0';
    ui_mover_place(&p->slide, 0, 0);
    ui_popup_open(&p->pop);
}

/* ================= 勾选弹窗 ================= */
static ui_check_popup_t *cp_active;
#define CP_ROW_H 10
#define CP_TOP   14

static uint8_t cp_vis(const ui_check_popup_t *p)
{
    uint8_t v = (uint8_t)((p->pop.h - CP_TOP - 2) / CP_ROW_H);
    return (v < p->count) ? v : p->count;
}
static uint8_t cp_first(const ui_check_popup_t *p)
{
    uint8_t vis = cp_vis(p);
    int16_t f = (int16_t)p->sel - (vis - 1);
    int16_t mx = (int16_t)(p->count - vis);
    if (f < 0) f = 0;
    if (f > mx) f = mx;
    return (uint8_t)f;
}

static void cp_draw(int16_t x, int16_t y)
{
    ui_check_popup_t *p = cp_active;
    char buf[TXT_BUF];
    uint8_t i, vis, first;
    int16_t cy;
    if (!p) return;
    draw_text_centered((int16_t)(x + p->pop.w / 2), (int16_t)(y + 3), p->title, &oled_font_6x8);
    vis = cp_vis(p); first = cp_first(p);
    for (i = 0; i < vis; i++) {
        p->item_text((uint8_t)(first + i), buf, TXT_BUF);
        oled_show_string((int16_t)(x + 10), (int16_t)(y + CP_TOP + i * CP_ROW_H), buf, &oled_font_6x8);
    }
    ui_mover_get(&p->cur, 0, &cy);
    oled_reverse_area((int16_t)(x + 4), (int16_t)(y + CP_TOP - 1 + cy),
                      (uint8_t)(p->pop.w - 8), CP_ROW_H, 2);
}

static uint8_t cp_tick(void)
{
    ui_check_popup_t *p = cp_active;
    if (!p) return 0;
    ui_mover_set(&p->cur, 0, (int16_t)((p->sel - cp_first(p)) * CP_ROW_H));
    return ui_mover_run(&p->cur);
}

static void cp_key(uint8_t key, ui_key_event_t ev)
{
    ui_check_popup_t *p = cp_active;
    if (!p) return;
    if (key == 0 && ev == UI_KEY_LONG) { ui_popup_close(); return; }
    if (ev == UI_KEY_CLICK && key == 0)
        p->sel = (uint8_t)((p->sel + p->count - 1) % p->count);
    else if (ev == UI_KEY_CLICK && key == 1)
        p->sel = (uint8_t)((p->sel + 1) % p->count);
    else if (ev == UI_KEY_LONG && key == 1)
        p->toggle(p->sel);
}

void ui_check_popup_init(ui_check_popup_t *p, const char *title, uint8_t count,
                         ui_item_text_fn item_text, ui_toggle_fn toggle)
{
    p->title = title;
    p->item_text = item_text;
    p->toggle = toggle;
    p->count = count;
    p->sel = 0;
    p->pop.w = 104; p->pop.h = 56;
    p->pop.draw = cp_draw;
    p->pop.tick = cp_tick;
    p->pop.on_key = cp_key;
    ui_mover_init_gains(&p->cur, 0, 0, (int16_t)(UI_MOVER_KP * 2), (int16_t)UI_MOVER_KD);
}

void ui_check_popup_open(ui_check_popup_t *p)
{
    cp_active = p;
    ui_mover_place(&p->cur, 0, (int16_t)((p->sel - cp_first(p)) * CP_ROW_H));
    ui_popup_open(&p->pop);
}

/* ================= 提示框 ================= */
static ui_msgbox_t *mb_active;

static void mb_draw(int16_t x, int16_t y)
{
    ui_msgbox_t *m = mb_active;
    int16_t cy;
    if (!m) return;
    cy = (int16_t)(y + (m->line2 ? (m->pop.h / 2 - m->font->h - 1)
                                 : (m->pop.h - m->font->h) / 2));
    draw_text_centered((int16_t)(x + m->pop.w / 2), cy, m->line1, m->font);
    if (m->line2)
        draw_text_centered((int16_t)(x + m->pop.w / 2),
                           (int16_t)(cy + m->font->h + 2), m->line2, m->font);
}

static void mb_key(uint8_t key, ui_key_event_t ev)
{
    (void)key;
    if (ev == UI_KEY_CLICK || ev == UI_KEY_LONG) ui_popup_close();
}

void ui_msgbox_init(ui_msgbox_t *m, const char *line1, const char *line2)
{
    m->line1 = line1;
    m->line2 = line2;
    m->font = &oled_font_6x8;
    m->pop.w = 104; m->pop.h = 34;
    m->pop.draw = mb_draw;
    m->pop.tick = 0;
    m->pop.on_key = mb_key;
}

void ui_msgbox_open(ui_msgbox_t *m)
{
    mb_active = m;
    ui_popup_open(&m->pop);
}

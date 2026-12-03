/*
 * ui_core.c —— 页面管理器实现（过渡/弹窗/待机/帧调度）
 * 行为与 Tem_OLED_Key V2 逐项对应：过渡增益 Kp*2、弹窗从上方滑入居中、
 * 关闭判据 y <= -h+8、动画期间满帧、静止按 Frame 间隔。
 */
#include "ui_core.h"
#include "ui_anim.h"
#include "oled_drv.h"

/* ---------------- 页面与过渡 ---------------- */
static const ui_page_t *cur_page;
static const ui_page_t *next_page;
static ui_mover_t       trans_mv;
static uint8_t          trans_active;

static const ui_page_t *standby_page;
static const ui_page_t *return_page;
static uint16_t         standby_timeout;   /* 节拍数，0=关 */
static uint16_t         idle_ticks;

/* ---------------- 弹窗 ---------------- */
static const ui_popup_t *pop;
static ui_mover_t        pop_mv;
static uint8_t           pop_closing;
static uint8_t           pop_anim;         /* 弹窗内容 tick() 报告的动画状态 */
static int16_t           pop_x, pop_cy;    /* 左边距 / 居中 Y */

/* ---------------- 调度 ---------------- */
static uint8_t  idle_frame_ticks = 1;
static uint16_t tick_cnt;
static uint16_t last_render;
static uint8_t  page_anim;                 /* 本页 tick() 报告的动画状态 */
static uint8_t  force_render;

void ui_init(const ui_page_t *first_page)
{
    ui_key_init();          /* 按键扫描状态一并复位，应用无需另调 */
    cur_page = first_page;
    next_page = 0;
    trans_active = 0;
    pop = 0;
    page_anim = 0;
    idle_ticks = 0;
    if (cur_page && cur_page->enter) cur_page->enter();
}

const ui_page_t *ui_current(void) { return cur_page; }

void ui_switch(const ui_page_t *page)
{
    if (!page || page == cur_page || trans_active) return;
    next_page = page;
    if (next_page->enter) next_page->enter();      /* 目标页先备好（如列表 snap） */
    ui_mover_init_gains(&trans_mv, 0, 0, (int16_t)(UI_MOVER_KP * 2), (int16_t)UI_MOVER_KD);
    ui_mover_set(&trans_mv, 0, UI_OLED_HEIGHT);
    trans_active = 1;
}

static void trans_tick(void)
{
    if (!trans_active) return;
    ui_mover_run(&trans_mv);
    if (ui_mover_arrived(&trans_mv)) {
        cur_page = next_page;
        next_page = 0;
        trans_active = 0;
    }
}

uint8_t ui_animating(void)
{
    if (trans_active) return 1;
    if (pop) {
        if (pop_closing) return 1;
        if (!ui_mover_arrived(&pop_mv)) return 1;
        if (pop_anim) return 1;
    }
    return page_anim;
}

/* ---------------- 弹窗 ---------------- */
void ui_popup_open(const ui_popup_t *p)
{
    if (!p) return;
    pop = p;
    pop_closing = 0;
    pop_x  = (int16_t)((UI_OLED_WIDTH - p->w) / 2);
    pop_cy = (int16_t)((UI_OLED_HEIGHT - p->h) / 2);
    ui_mover_init_gains(&pop_mv, 0, (int16_t)-p->h, (int16_t)(UI_MOVER_KP * 2), (int16_t)UI_MOVER_KD);
    ui_mover_set(&pop_mv, 0, pop_cy);
}

void ui_popup_close(void)
{
    if (!pop || pop_closing) return;
    pop_closing = 1;
    ui_mover_set(&pop_mv, 0, (int16_t)-pop->h);
}

uint8_t ui_popup_active(void) { return pop != 0; }

static void popup_tick(void)
{
    int16_t y;
    if (!pop) { pop_anim = 0; return; }
    ui_mover_run(&pop_mv);
    pop_anim = (pop->tick) ? pop->tick() : 0;
    ui_mover_get(&pop_mv, 0, &y);
    if (pop_closing && y <= (int16_t)-pop->h + 8) pop = 0;
}

static void popup_draw(void)
{
    int16_t y, x;
    if (!pop) return;
    ui_mover_get(&pop_mv, 0, &y);
    x = pop_x;
    /* 高速边框：清黑底 + 1 px 圆角边框（圆角由 clear 的收边 + 四角点构成） */
    oled_clear_area(x, y, pop->w, pop->h, 2);
    oled_draw_line((int16_t)(x + 2), y, (int16_t)(x + pop->w - 3), y);
    oled_draw_line((int16_t)(x + 2), (int16_t)(y + pop->h - 1), (int16_t)(x + pop->w - 3), (int16_t)(y + pop->h - 1));
    oled_draw_line(x, (int16_t)(y + 2), x, (int16_t)(y + pop->h - 3));
    oled_draw_line((int16_t)(x + pop->w - 1), (int16_t)(y + 2), (int16_t)(x + pop->w - 1), (int16_t)(y + pop->h - 3));
    oled_draw_point((int16_t)(x + 1), (int16_t)(y + 1));
    oled_draw_point((int16_t)(x + pop->w - 2), (int16_t)(y + 1));
    oled_draw_point((int16_t)(x + 1), (int16_t)(y + pop->h - 2));
    oled_draw_point((int16_t)(x + pop->w - 2), (int16_t)(y + pop->h - 2));
    if (pop->draw) pop->draw(x, y);
}

/* ---------------- 待机 ---------------- */
void ui_set_standby(const ui_page_t *page, uint16_t timeout_ticks)
{
    standby_page = page;
    standby_timeout = timeout_ticks;
    idle_ticks = 0;
}

void ui_activity(void) { idle_ticks = 0; }
void ui_set_idle_frame_ticks(uint8_t ticks) { idle_frame_ticks = ticks ? ticks : 1; }

/* ---------------- 节拍 ---------------- */
void ui_tick(void)
{
    uint8_t k, got_event = 0;

    tick_cnt++;
    ui_key_scan();

    /* 待机中：任意事件 -> 切回原页并吞掉 */
    if (standby_page && cur_page == standby_page && !trans_active) {
        for (k = 0; k < UI_KEY_COUNT; k++) {
            if (ui_key_take(k) != UI_KEY_NONE) got_event = 1;
        }
        if (got_event) {
            const ui_page_t *back = return_page ? return_page : cur_page;
            return_page = 0;
            ui_switch(back);
            force_render = 1;
        }
        trans_tick();
        popup_tick();
        page_anim = (cur_page && cur_page->tick) ? cur_page->tick() : 0;
        return;
    }

    /* 正常分发：弹窗优先，过渡期间不分发 */
    for (k = 0; k < UI_KEY_COUNT; k++) {
        ui_key_event_t ev = ui_key_take(k);
        if (ev == UI_KEY_NONE) continue;
        got_event = 1;
        if (trans_active) continue;                       /* 吞掉 */
        if (pop) { if (pop->on_key) pop->on_key(k, ev); }
        else if (cur_page && cur_page->on_key) cur_page->on_key(k, ev);
    }

    if (got_event) { idle_ticks = 0; force_render = 1; }
    else if (standby_timeout && standby_page && cur_page != standby_page && !pop) {
        if (++idle_ticks >= standby_timeout) {
            return_page = cur_page;
            idle_ticks = 0;
            ui_switch(standby_page);
        }
    }

    trans_tick();
    popup_tick();
    page_anim = (cur_page && cur_page->tick) ? cur_page->tick() : 0;
}

/* ---------------- 渲染 ---------------- */
void ui_render(void)
{
    if (!cur_page) return;
    if (!ui_animating() && !force_render &&
        (uint16_t)(tick_cnt - last_render) < idle_frame_ticks) return;
    last_render = tick_cnt;
    force_render = 0;

    oled_clear();
    if (trans_active) {
        int16_t dy;
        ui_mover_get(&trans_mv, 0, &dy);
        oled_set_y_offset((int16_t)(dy - UI_OLED_HEIGHT));   /* 新页在上 */
        if (next_page && next_page->draw) next_page->draw();
        oled_set_y_offset(dy);                               /* 旧页向下退出 */
        if (cur_page->draw) cur_page->draw();
        oled_set_y_offset(0);
        oled_draw_line(0, (int16_t)(dy - 1), (int16_t)(UI_OLED_WIDTH - 1), (int16_t)(dy - 1));
        oled_draw_line(0, dy, (int16_t)(UI_OLED_WIDTH - 1), dy);
    } else {
        if (cur_page->draw) cur_page->draw();
    }
    popup_draw();
    oled_update();
}

/*
 * host_core.c —— ui_core + ui_widgets 集成测试（模拟一个两键小应用）：
 * 页面切换过渡、列表导航、参数弹窗滑动、勾选弹窗、待机进出、图标页。
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "ui_core.h"
#include "ui_widgets.h"
#include "oled_drv.h"

/* ---------- 假 port ---------- */
static uint8_t key_level[UI_KEY_COUNT];
uint8_t ui_port_key_pressed(uint8_t idx) { return key_level[idx]; }
static long dat_bytes;
void ui_port_i2c_write(uint8_t a, uint8_t c, const uint8_t *d, uint16_t n)
{ (void)a; (void)d; if (c == 0x40) dat_bytes += n; }

/* ---------- 模拟节拍 ---------- */
static void run(int ticks)
{
    int i;
    for (i = 0; i < ticks; i++) { ui_tick(); ui_render(); ui_render(); }
}
static void click(uint8_t k)
{
    key_level[k] = 1; run(3);
    key_level[k] = 0; run(1);
}
static void longpress(uint8_t k)
{
    key_level[k] = 1; run(12);
    key_level[k] = 0; run(1);
}

/* ---------- 页面 A：静态页 ---------- */
static void draw_a(void) { oled_show_string(0, 0, "PAGE A", &oled_font_8x16); }
static const ui_page_t page_a = { draw_a, 0, 0, 0 };

/* ---------- 页面 B：列表页 ---------- */
static const char *items[5] = { "Alpha", "Beta", "Gamma", "Delta", "Epsilon" };
static void item_text(uint8_t i, char *buf, uint8_t n) { snprintf(buf, n, "%s", items[i]); }
static ui_list_t list;
static void draw_b(void) { ui_list_draw(&list); }
static uint8_t tick_b(void) { return ui_list_tick(&list); }
static void key_b(uint8_t k, ui_key_event_t ev) { ui_list_key(&list, k, ev); }
static const ui_page_t page_b = { draw_b, tick_b, key_b, 0 };

/* ---------- 待机页 ---------- */
static void draw_s(void) { oled_show_string(0, 0, "Zzz", &oled_font_8x16); }
static const ui_page_t page_s = { draw_s, 0, 0, 0 };

/* ---------- 图标页 ---------- */
static const uint8_t icon0[16] = { 0xFF,0x81,0x81,0x81,0x81,0x81,0x81,0xFF,
                                   0xFF,0x81,0x81,0x81,0x81,0x81,0x81,0xFF };
static const uint8_t *icons[4] = { icon0, icon0, icon0, icon0 };
static const char *icon_names[4] = { "One", "Two", "Three", "Four" };
static ui_icons_t iconpg;
static void draw_i(void) { ui_icons_draw(&iconpg); }
static uint8_t tick_i(void) { return ui_icons_tick(&iconpg); }
static void key_i(uint8_t k, ui_key_event_t ev) { ui_icons_key(&iconpg, k, ev); }
static const ui_page_t page_i = { draw_i, tick_i, key_i, 0 };

/* ---------- 参数弹窗 ---------- */
static int val_idx;
static const char *vals[3] = { "LOW", "MID", "HIGH" };
static void val_text(char *buf, uint8_t n) { snprintf(buf, n, "%s", vals[val_idx]); }
static void val_adj(int8_t dir) { val_idx = (val_idx + dir + 3) % 3; }
static ui_value_popup_t vp;

/* ---------- 勾选弹窗 ---------- */
static int toggled[4];
static void chk_text(uint8_t i, char *buf, uint8_t n) { snprintf(buf, n, "Item%d: %s", i, toggled[i] ? "ON" : "OFF"); }
static void chk_toggle(uint8_t i) { toggled[i] = !toggled[i]; }
static ui_check_popup_t cp;

int main(void)
{
    oled_init();
    ui_list_init(&list, &oled_font_8x16, 5, item_text, 0);
    ui_icons_init(&iconpg, icons, icon_names, 4, 8, 16, &oled_font_6x8);
    ui_value_popup_init(&vp, "Level", val_text, val_adj);
    ui_check_popup_init(&cp, "Switches", 4, chk_text, chk_toggle);

    /* 1) 首页与渲染 */
    ui_init(&page_a);
    run(5);
    assert(ui_current() == &page_a);
    assert(dat_bytes > 0);
    printf("page A render ok (%ld data bytes)\n", dat_bytes);

    /* 2) 切到列表页：过渡后 current 变更 */
    ui_switch(&page_b);
    assert(ui_animating());
    run(40);
    assert(ui_current() == &page_b);
    assert(!ui_animating());
    printf("transition A->B ok\n");

    /* 3) 列表导航 */
    click(1); run(20);
    click(1); run(20);
    assert(list.sel == 2);
    click(0); run(20);
    assert(list.sel == 1);
    printf("list nav ok (sel=%d)\n", list.sel);

    /* 4) 参数弹窗：打开、切值、长按关闭 */
    ui_value_popup_open(&vp);
    assert(ui_popup_active());
    run(40);
    click(1); run(30);                       /* adjust(+1) 带滑动 */
    assert(val_idx == 1);
    longpress(0); run(40);                   /* 键0 长按关闭 */
    assert(!ui_popup_active());
    printf("value popup ok (val=%s)\n", vals[val_idx]);

    /* 5) 勾选弹窗：移动、长按切换、关闭 */
    ui_check_popup_open(&cp);
    run(40);
    click(1); run(20);
    assert(cp.sel == 1);
    longpress(1); run(20);                   /* toggle(1) */
    assert(toggled[1] == 1);
    longpress(0); run(40);
    assert(!ui_popup_active());
    printf("check popup ok (toggled[1]=%d)\n", toggled[1]);

    /* 6) 待机：50 拍无操作进入，按键返回 */
    ui_set_standby(&page_s, 50);
    run(60);
    assert(ui_current() == &page_s);
    click(1); run(40);
    assert(ui_current() == &page_b);
    ui_set_standby(0, 0);
    printf("standby enter/exit ok\n");

    /* 7) 图标页 */
    ui_switch(&page_i);
    run(40);
    assert(ui_current() == &page_i);
    click(1); run(30);
    assert(iconpg.sel == 1);
    printf("icon page ok (sel=%d)\n", iconpg.sel);

    printf("ALL PASS (core+widgets)\n");
    return 0;
}

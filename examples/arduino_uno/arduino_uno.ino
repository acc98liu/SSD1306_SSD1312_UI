/*
 * arduino_uno.ino —— SSD1306_SSD1312_UI 库 Arduino Uno 示例（自带 port 实现）
 *
 * 演示：图标页（主页）-> 列表页 -> 参数弹窗 / 勾选弹窗，30 秒无操作进待机。
 * 键位（库的两键约定）：键0 = D2，键1 = D9（均为按键接地、内部上拉）
 *   单击 键0/键1   ：上/左、下/右移动
 *   长按 键1       ：确认（主页进列表；列表第 0 项开参数弹窗、第 1 项开勾选弹窗）
 *   长按 键0       ：返回（列表回主页；弹窗内关闭弹窗，由弹窗自身处理）
 *
 * 配置：芯片选择在库的 ui_config.h（或编译参数 -D），详见 README。
 */

/* 平台说明：本示例需要两处库配置（都在库的 ui_config.h 里改，
 * 或用编译参数；草图的 #define 抵达不了库源文件，详见 README）：
 * 1) 芯片选择：UI_OLED_CHIP 改为 UI_CHIP_SSD1306（或 -DUI_OLED_CHIP=1）；
 * 2) AVR 字库 Flash 存放：按 ui_config.h 里的说明取消三行注释，
 *    否则 2 KB 字库占 SRAM，Uno 上会超内存。 */

#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>

#include "ui_port.h"      /* 先包含它，port 函数定义才能拿到 extern "C" 链接 */
#include "oled_drv.h"
#include "oled_font.h"
#include "ui_core.h"
#include "ui_widgets.h"

/* ================= port 实现（Wire + GPIO） ================= */
#define KEY1_PIN  2       /* 库的键0 */
#define KEY2_PIN  9       /* 库的键1 */

void ui_port_i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t len)
{
    /* Wire 缓冲只有 32 字节：每帧以控制字节开头，数据按 16 字节分片发送。
     * 页寻址模式下分片传输靠列地址自增续接，是 SSD1306 的常规做法。 */
    uint16_t off = 0;
    if (len == 0) {
        Wire.beginTransmission(addr7);
        Wire.write(ctrl);
        Wire.endTransmission();
        return;
    }
    while (off < len) {
        uint16_t chunk = len - off;
        if (chunk > 16) chunk = 16;
        Wire.beginTransmission(addr7);
        Wire.write(ctrl);
        Wire.write(data + off, (size_t)chunk);
        Wire.endTransmission();
        off = (uint16_t)(off + chunk);
    }
}

uint8_t ui_port_key_pressed(uint8_t idx)
{
    uint8_t pin = (idx == 0) ? KEY1_PIN : KEY2_PIN;
    return (digitalRead(pin) == LOW) ? 1 : 0;   /* 上拉输入，按下接地为 LOW */
}

/* ================= 图标（16x16，页打包格式，放 Flash） ================= */
static const uint8_t icon_home[32] PROGMEM = {0x00,0x80,0xC0,0xE0,0xF0,0xF8,0xFC,0xFE,0xFE,0xFC,0xF8,0xF0,0xE0,0xC0,0x80,0x00,0x00,0x00,0x7F,0x7F,0x40,0x40,0x40,0x5C,0x5C,0x40,0x40,0x40,0x7F,0x7F,0x00,0x00};
static const uint8_t icon_temp[32] PROGMEM = {0x00,0x00,0x00,0x00,0x00,0x80,0x7E,0x01,0x01,0x7E,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0F,0x10,0x20,0x2E,0x2E,0x20,0x10,0x0F,0x00,0x00,0x00,0x00};
static const uint8_t icon_light[32] PROGMEM = {0x00,0x00,0x02,0x00,0xF4,0xF8,0x98,0x9B,0x9B,0x98,0xF8,0xF4,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x19,0x3F,0x3F,0x19,0x01,0x00,0x00,0x00,0x00,0x00};
static const uint8_t icon_set[32] PROGMEM = {0x00,0x00,0x00,0x60,0xF8,0x04,0xF2,0xFA,0xFA,0xF2,0x04,0xF8,0x60,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x02,0x04,0x05,0x05,0x04,0x02,0x01,0x00,0x00,0x00,0x00};
static const uint8_t *const home_icons[4] = { icon_home, icon_temp, icon_light, icon_set };
static const char *const home_names[4] = { "Home", "Temp", "Light", "Set" };

/* ================= 应用状态与回调 ================= */
static ui_icons_t icons;
static ui_list_t  list;

static const char *const list_items[5] = { "Level", "Switches", "Font", "Frame", "About" };
static void list_text(uint8_t idx, char *buf, uint8_t n)
{
    snprintf(buf, n, "%s", list_items[idx]);
}

/* 参数弹窗：Level 三档循环 */
static int level_idx;
static const char *const level_vals[3] = { "LOW", "MID", "HIGH" };
static void level_text(char *buf, uint8_t n) { snprintf(buf, n, "%s", level_vals[level_idx]); }
static void level_adj(int8_t dir) { level_idx = (level_idx + dir + 3) % 3; }
static ui_value_popup_t level_pop;

/* 勾选弹窗：三个开关 */
static int sw_state[3];
static const char *const sw_names[3] = { "Lamp", "Fan", "Alarm" };
static void sw_text(uint8_t idx, char *buf, uint8_t n)
{
    snprintf(buf, n, "%s: %s", sw_names[idx], sw_state[idx] ? "ON" : "OFF");
}
static void sw_toggle(uint8_t idx) { sw_state[idx] = !sw_state[idx]; }
static ui_check_popup_t sw_pop;

/* ================= 页面（对象互引，先声明回调原型） ================= */
static void home_draw(void);
static uint8_t home_tick(void);
static void home_key(uint8_t key, ui_key_event_t ev);
static void home_enter(void);
static void list_draw(void);
static uint8_t list_tick(void);
static void list_key(uint8_t key, ui_key_event_t ev);
static void list_enter(void);
static void standby_draw(void);

static const ui_page_t home_page    = { home_draw, home_tick, home_key, home_enter };
static const ui_page_t list_page    = { list_draw, list_tick, list_key, list_enter };
static const ui_page_t standby_page = { standby_draw, 0, 0, 0 };

static void home_draw(void) { ui_icons_draw(&icons); }
static uint8_t home_tick(void) { return ui_icons_tick(&icons); }
static void home_enter(void) { ui_icons_snap(&icons); }
static void home_key(uint8_t key, ui_key_event_t ev)
{
    ui_icons_key(&icons, key, ev);                    /* 单击左右移 */
    if (key == 1 && ev == UI_KEY_LONG)                /* 键1 长按进列表 */
        ui_switch(&list_page);
}

static void list_draw(void) { ui_list_draw(&list); }
static uint8_t list_tick(void) { return ui_list_tick(&list); }
static void list_enter(void) { ui_list_snap(&list); }
static void list_key(uint8_t key, ui_key_event_t ev)
{
    ui_list_key(&list, key, ev);                      /* 单击上下移 */
    if (ev != UI_KEY_LONG) return;
    if (key == 1) {                                   /* 键1 长按确认 */
        if (list.sel == 0) ui_value_popup_open(&level_pop);
        else if (list.sel == 1) ui_check_popup_open(&sw_pop);
    } else if (key == 0) {                            /* 键0 长按返回主页 */
        ui_switch(&home_page);
    }
    /* 弹窗打开时按键由核心直接分发给弹窗，页面收不到，键0 长按关弹窗
     * 由弹窗自身处理，不会在这里误触发返回。 */
}

static void standby_draw(void)
{
    oled_show_string(28, 16, "STANDBY", &oled_font_8x16);
    oled_show_string(16, 40, "press any key", &oled_font_6x8);
}

/* ================= Arduino 入口 ================= */
void setup(void)
{
    pinMode(KEY1_PIN, INPUT_PULLUP);
    pinMode(KEY2_PIN, INPUT_PULLUP);
    Wire.begin();                 /* SDA=A4，SCL=A5 */
    Wire.setClock(400000);

    oled_init();
    ui_key_init();
    ui_icons_init(&icons, home_icons, home_names, 4, 16, 16, &oled_font_6x8);
    ui_list_init(&list, &oled_font_8x16, 5, list_text, 0);
    ui_value_popup_init(&level_pop, "Level", level_text, level_adj);
    ui_check_popup_init(&sw_pop, "Switches", 3, sw_text, sw_toggle);

    ui_init(&home_page);
    ui_set_standby(&standby_page, 1500);   /* 30 s = 1500 拍 x 20 ms */
}

void loop(void)
{
    /* 节拍只推进状态：ui_tick() 内部扫键、分发事件、推进运动器，
     * 绝不在此绘制或发 I2C；绘制与发送全在 ui_render() 里（主循环）。 */
    static uint32_t last_ms = 0;
    uint32_t now = millis();
    if (now - last_ms >= UI_TICK_MS) {
        last_ms = now;
        ui_tick();
    }
    ui_render();
}

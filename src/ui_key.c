/*
 * ui_key.c —— 按键扫描实现（逻辑与 STM32/Arduino 两版实测驱动一致，
 * 平台差异只剩 ui_port_key_pressed 一个读函数）
 */
#include "ui_key.h"
#include "ui_port.h"

#define LONG_TICKS  (UI_KEY_LONG_MS / UI_TICK_MS)

typedef struct {
    uint8_t cnt;         /* 连续按下节拍数 */
    uint8_t last;        /* 上拍是否按下 */
    uint8_t long_fired;  /* 本次按压已报长按 */
    uint8_t pending;     /* 待取事件（ui_key_event_t） */
} key_state_t;

static key_state_t keys[UI_KEY_COUNT];

void ui_key_init(void)
{
    uint8_t i;
    for (i = 0; i < UI_KEY_COUNT; i++) {
        keys[i].cnt = 0;
        keys[i].last = 0;
        keys[i].long_fired = 0;
        keys[i].pending = UI_KEY_NONE;
    }
}

void ui_key_scan(void)
{
    uint8_t i;
    for (i = 0; i < UI_KEY_COUNT; i++) {
        key_state_t *k = &keys[i];
        uint8_t pressed = ui_port_key_pressed(i) ? 1 : 0;

        if (pressed) {
            if (k->cnt < 0xFF) k->cnt++;
            if (!k->last) k->long_fired = 0;                    /* 新一次按压 */
            if (k->cnt >= LONG_TICKS && !k->long_fired) {
                k->pending = UI_KEY_LONG;                       /* 按满阈值立即报长按 */
                k->long_fired = 1;
            }
        } else {
            if (k->cnt && !k->long_fired)
                k->pending = UI_KEY_CLICK;                      /* 松手报单击 */
            k->cnt = 0;
        }
        k->last = pressed;
    }
}

ui_key_event_t ui_key_take(uint8_t idx)
{
    ui_key_event_t e;
    if (idx >= UI_KEY_COUNT) return UI_KEY_NONE;
    e = (ui_key_event_t)keys[idx].pending;
    keys[idx].pending = UI_KEY_NONE;
    return e;
}

ui_key_event_t ui_key_peek(uint8_t idx)
{
    if (idx >= UI_KEY_COUNT) return UI_KEY_NONE;
    return (ui_key_event_t)keys[idx].pending;
}

uint8_t ui_key_down(uint8_t idx)
{
    if (idx >= UI_KEY_COUNT) return 0;
    return keys[idx].last;
}

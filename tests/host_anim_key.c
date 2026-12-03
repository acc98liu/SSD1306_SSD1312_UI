/*
 * host_anim_key.c —— ui_anim / ui_key 主机测试：
 * 运动器到位性、进度条目标、按键事件时序（脚本化电平）。
 */
#include <stdio.h>
#include <assert.h>
#include "ui_anim.h"
#include "ui_key.h"

/* --- 假按键电平：script[tick] 给出每个按键当前是否按下 --- */
static uint8_t script[64];
static int     tick_now;
uint8_t ui_port_key_pressed(uint8_t idx) { (void)idx; return script[tick_now]; }
void ui_port_i2c_write(uint8_t a, uint8_t c, const uint8_t *d, uint16_t n)
{ (void)a; (void)c; (void)d; (void)n; }

static void run_ticks(int n)
{
    int i;
    for (i = 0; i < n && tick_now < 63; i++) { ui_key_scan(); tick_now++; }
}

int main(void)
{
    /* --- 运动器：(0,0)->(100,50) 应在有限拍内到位且终点精确 --- */
    {
        ui_mover_t m;
        int t = 0;
        ui_mover_init(&m, 0, 0);
        ui_mover_set(&m, 100, 50);
        while (ui_mover_run(&m) && t < 200) t++;
        assert(m.x_now == 100 && m.y_now == 50);
        assert(ui_mover_arrived(&m));
        printf("mover +x/+y arrived in %d ticks\n", t + 1);

        ui_mover_set(&m, -40, -20);          /* 反向 */
        t = 0;
        while (ui_mover_run(&m) && t < 200) t++;
        assert(m.x_now == -40 && m.y_now == -20);
        printf("mover reverse arrived in %d ticks\n", t + 1);
    }

    /* --- 进度条：full=120，index 2/5 -> 目标 72 --- */
    {
        ui_pbar_t b;
        int t = 0;
        ui_pbar_init(&b, 1000, 120);
        ui_pbar_set_ratio(&b, 2, 5);
        assert(b.target == 72);
        while (ui_pbar_run(&b) && t < 200) t++;
        assert(b.current == 72);
        printf("pbar reached 72 in %d ticks\n", t + 1);
    }

    /* --- 按键：短按 3 拍松手 -> CLICK --- */
    ui_key_init();
    tick_now = 0;
    script[0] = script[1] = script[2] = 1;
    script[3] = 0;
    run_ticks(4);
    assert(ui_key_take(0) == UI_KEY_CLICK);
    assert(ui_key_take(0) == UI_KEY_NONE);   /* 取走即清 */
    printf("key short press -> CLICK ok\n");

    /* --- 按键：按满 10 拍 -> LONG（按住期间触发），松手不补 CLICK --- */
    {
        int i;
        for (i = 0; i < 64; i++) script[i] = 0;
        tick_now = 0;
        for (i = 0; i < 15; i++) script[i] = 1;
        run_ticks(10);
        assert(ui_key_peek(0) == UI_KEY_LONG);   /* 第 10 拍已触发 */
        assert(ui_key_take(0) == UI_KEY_LONG);
        run_ticks(6);                            /* 松手 */
        assert(ui_key_take(0) == UI_KEY_NONE);
        printf("key long press -> LONG ok, no trailing CLICK\n");
    }

    /* --- 按键：9 拍松手 -> 仍是 CLICK（未达长按阈值） --- */
    {
        int i;
        for (i = 0; i < 64; i++) script[i] = 0;
        tick_now = 0;
        for (i = 0; i < 9; i++) script[i] = 1;
        run_ticks(10);
        assert(ui_key_take(0) == UI_KEY_CLICK);
        printf("key 9-tick press -> CLICK ok\n");
    }

    printf("ALL PASS (anim+key)\n");
    return 0;
}

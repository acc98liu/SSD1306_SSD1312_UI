/*
 * ui_anim.c —— 运动器实现（数学与 Easy_UI / Tem_OLED_Key 实测版逐项一致）
 */
#include "ui_anim.h"
#include <stdlib.h>

#define Q12        12
#define STEP_MAX   16     /* 单拍最大步进（像素） */
#define SNAP_THR   1      /* 吸附阈值：误差 ≤1 px 直接到位 */
#define ARRIVE_THR 2      /* arrived 判定阈值 */

static int16_t clamp_step(int32_t v)
{
    if (v >  STEP_MAX) return  STEP_MAX;
    if (v < -STEP_MAX) return -STEP_MAX;
    return (int16_t)v;
}

/* ---------------- 二维 PD ---------------- */
void ui_mover_init_gains(ui_mover_t *m, int16_t x, int16_t y, int16_t kp, int16_t kd)
{
    m->x_now = m->x_tar = x;
    m->y_now = m->y_tar = y;
    m->kp = kp; m->kd = kd;
    m->prev_x = m->prev_y = 0;
}

void ui_mover_init(ui_mover_t *m, int16_t x, int16_t y)
{
    ui_mover_init_gains(m, x, y, (int16_t)UI_MOVER_KP, (int16_t)UI_MOVER_KD);
}

void ui_mover_set(ui_mover_t *m, int16_t x, int16_t y)
{
    m->x_tar = x; m->y_tar = y;
}

void ui_mover_place(ui_mover_t *m, int16_t x, int16_t y)
{
    m->x_now = m->x_tar = x;
    m->y_now = m->y_tar = y;
    m->prev_x = m->prev_y = 0;
}

uint8_t ui_mover_run(ui_mover_t *m)
{
    int16_t ex = (int16_t)(m->x_tar - m->x_now);
    int16_t ey = (int16_t)(m->y_tar - m->y_now);
    int32_t outx = ((int32_t)ex * m->kp + ((int32_t)ex - m->prev_x) * m->kd + (1 << (Q12 - 1))) >> Q12;
    int32_t outy = ((int32_t)ey * m->kp + ((int32_t)ey - m->prev_y) * m->kd + (1 << (Q12 - 1))) >> Q12;
    int16_t sx = clamp_step(outx);
    int16_t sy = clamp_step(outy);

    /* 最小步进保证：误差 2~4 px 时 P 项会被定点舍入成 0，原版在此渐近
     * 停滞（应用层靠 arrived 的 2px 阈值掩盖）；库内强制 ±1 px 收尾，
     * 使 run() 必然在有限拍内返回 0，手感无可感变化。 */
    if (sx == 0 && abs(ex) > SNAP_THR) sx = (ex > 0) ? 1 : -1;
    if (sy == 0 && abs(ey) > SNAP_THR) sy = (ey > 0) ? 1 : -1;

    m->x_now = (int16_t)(m->x_now + sx);
    m->y_now = (int16_t)(m->y_now + sy);

    m->prev_x = ex;
    m->prev_y = ey;

    if (abs(ex) <= SNAP_THR && abs(ey) <= SNAP_THR) {
        m->x_now = m->x_tar;
        m->y_now = m->y_tar;
    }
    return (m->x_now != m->x_tar) || (m->y_now != m->y_tar);
}

uint8_t ui_mover_arrived(const ui_mover_t *m)
{
    int16_t ex = (int16_t)(m->x_tar - m->x_now);
    int16_t ey = (int16_t)(m->y_tar - m->y_now);
    return (abs(ex) <= ARRIVE_THR && abs(ey) <= ARRIVE_THR);
}

void ui_mover_get(const ui_mover_t *m, int16_t *x, int16_t *y)
{
    if (x) *x = m->x_now;
    if (y) *y = m->y_now;
}

/* ---------------- 一维 P ---------------- */
void ui_pbar_init(ui_pbar_t *b, int16_t kp, int16_t full)
{
    b->current = 0;
    b->target  = 0;
    b->kp      = kp;
    b->full    = full;
}

void ui_pbar_set_ratio(ui_pbar_t *b, uint16_t index, uint16_t total)
{
    if (total == 0) total = 1;
    b->target = (int16_t)(((uint32_t)(index + 1) * (uint32_t)b->full) / total);
}

void ui_pbar_set_target(ui_pbar_t *b, int16_t px)
{
    b->target = px;
}

uint8_t ui_pbar_run(ui_pbar_t *b)
{
    int16_t err = (int16_t)(b->target - b->current);
    int16_t ae  = (err >= 0) ? err : (int16_t)-err;

    if (ae > SNAP_THR) {
        int16_t step = (int16_t)(((int32_t)err * b->kp + (1 << (Q12 - 1))) >> Q12);
        int16_t next;
        step = clamp_step(step);
        if (step == 0) step = (err > 0) ? 1 : -1;   /* 同 mover 的最小步进保证 */
        next = (int16_t)(b->current + step);
        if ((step > 0 && next > b->target) || (step < 0 && next < b->target))
            next = b->target;                       /* 防过冲 */
        b->current = next;
    } else {
        b->current = b->target;
    }
    return b->current != b->target;
}

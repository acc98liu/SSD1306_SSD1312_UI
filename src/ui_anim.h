/*
 * ui_anim.h —— 运动器：二维 PD 移动 + 一维 P 进度（纯 C 定点，无平台依赖）
 *
 * 承自 Easy_UI 的 ui_move / ProgressBar，两代工程实测手感参数保持不变：
 * Q12 定点，默认 Kp=1000、Kd=60，单步限幅 ±16 px，误差 ≤1 px 吸附到位。
 * （原 STM32 版 move8_run 从不更新 prev 误差、D 项退化的问题在此已修正——
 *   Arduino 移植版先行验证，参数手感不变。）
 *
 * 用法：ui_tick()（20 ms 节拍）里对每个在用运动器调一次 *_run()；
 * 返回 1 表示仍在运动，ui_core 据此判断是否需要整帧重绘。
 */
#ifndef UI_ANIM_H
#define UI_ANIM_H

#include <stdint.h>
#include "ui_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- 二维 PD 运动器 ---------- */
typedef struct {
    int16_t x_now, y_now;   /* 当前坐标（可负） */
    int16_t x_tar, y_tar;   /* 目标坐标 */
    int16_t kp, kd;         /* 增益（Q12） */
    int16_t prev_x, prev_y; /* 上拍误差（D 项用） */
} ui_mover_t;

void    ui_mover_init(ui_mover_t *m, int16_t x, int16_t y);           /* 默认增益 */
void    ui_mover_init_gains(ui_mover_t *m, int16_t x, int16_t y, int16_t kp, int16_t kd);
void    ui_mover_set(ui_mover_t *m, int16_t x, int16_t y);            /* 设目标 */
void    ui_mover_place(ui_mover_t *m, int16_t x, int16_t y);          /* 瞬移（当前=目标） */
uint8_t ui_mover_run(ui_mover_t *m);                                  /* 推进一拍，1=仍在动 */
uint8_t ui_mover_arrived(const ui_mover_t *m);
void    ui_mover_get(const ui_mover_t *m, int16_t *x, int16_t *y);

/* ---------- 一维 P 运动器（进度条/滚动条） ---------- */
typedef struct {
    int16_t current;        /* 当前值（像素） */
    int16_t target;         /* 目标值（像素） */
    int16_t kp;             /* 增益（Q12） */
    int16_t full;           /* 满量程像素数（行程长度） */
} ui_pbar_t;

void    ui_pbar_init(ui_pbar_t *b, int16_t kp, int16_t full);
void    ui_pbar_set_ratio(ui_pbar_t *b, uint16_t index, uint16_t total); /* 目标=(index+1)*full/total */
void    ui_pbar_set_target(ui_pbar_t *b, int16_t px);
uint8_t ui_pbar_run(ui_pbar_t *b);                                       /* 1=仍在动 */

#ifdef __cplusplus
}
#endif

#endif /* UI_ANIM_H */

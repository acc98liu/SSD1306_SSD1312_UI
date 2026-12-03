/*
 * CubeAnim_lib.cpp —— 开机/待机动画绘制（应用内容，非库本体）
 * 自 Tem_OLED_Key 的 CubeAnim.cpp 移植：绘制调用由旧驱动 API 换成
 * 本库 oled_drv API，数学与原版逐项一致。原 BootAnim 的阻塞式全程
 * 驱动不在此列——回归示例里开机序列由启动页的 tick 按节拍推进
 * （同样的 0.4s 定格 / 1.35s smoothstep+PD / 三段幕布时序）。
 */
#include <Arduino.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <string.h>
#include "oled_drv.h"
#include "oled_font.h"
#include "CubeAnim_lib.h"

/* ---------- 开机/待机动画：线框方体 + 3D 双环标志 ----------
 * 开机：方体起始姿态定格 0.4s 后开始旋转——起始 -45°、结束 +150°
 * （均为"顶角超前"，总转角 195°），目标角走 smoothstep 曲线
 * （1.35s，中段快、两端慢），实际角由 PD 控制器跟踪收尾；
 * 底部 "Design by X__X" 字幕同步走三段幕布（展开->展示->收合），
 * 终帧再定格 0.15s，随后由 setup 的 switchPage 衔接滑入总览页。
 * 待机：DrawMastercard3D 画 8px 厚的 3D 双环交叠标志匀速旋转。
 * 本模块只往显存画图（BootAnim 除外：它自带清屏/发送/延时）。 */
void DrawCubeEx(float angleDeg, int16_t cy, int16_t scale)   /* 只绘制到显存，不清屏不发送 */
{
    static const int8_t V[8][3] = {
        {-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1},
        {-1, 1,-1},{1, 1,-1},{1, 1,1},{-1, 1,1}
    };
    static const uint8_t E[12][2] = {
        {0,1},{1,2},{2,3},{3,0},   /* 上面 */
        {4,5},{5,6},{6,7},{7,4},   /* 下面 */
        {0,4},{1,5},{2,6},{3,7}    /* 竖边 */
    };
    const float tilt = -0.42f;             /* 固定俯角（弧度） */
    const float ct = cosf(tilt), st = sinf(tilt);
    const int16_t CX = 64;

    float a = angleDeg * 0.0174533f;
    float ca = cosf(a), sa = sinf(a);
    int16_t px[8], py[8];
    for (uint8_t i = 0; i < 8; i++) {
        float x = V[i][0], y = V[i][1], z = V[i][2];
        float rx = x * ca + z * sa;            /* 绕竖直轴（Y）旋转 */
        float rz = -x * sa + z * ca;
        float ry = y * ct - rz * st;           /* 再绕 X 轴固定俯角 */
        px[i] = CX + (int16_t)(rx * (float)scale);
        py[i] = cy + (int16_t)(ry * (float)scale);
    }
    for (uint8_t i = 0; i < 12; i++)
        oled_draw_line(px[E[i][0]], py[E[i][0]], px[E[i][1]], py[E[i][1]]);
}

/* 待机 3D 立体厚万事达商标（放大版：双层前后圆环 + 外轮廓厚度侧棱 + 7条交叠横纹，总厚 8px） */
void DrawMastercard3D(float angleDeg, int16_t cy)
{
    static const int8_t PROGMEM C16[16][2] = {
        {100,0},{92,38},{71,71},{38,92},{0,100},{-38,92},{-71,71},{-92,38},
        {-100,0},{-92,-38},{-71,-71},{-38,-92},{0,-100},{38,-92},{71,-71},{92,-38}
    };
    static const int8_t PROGMEM STRIPES[7][2] = { /* {y*10, halfWidth*10}，对应 R=18, CX_OFF=11 */
        {-105, 36}, {-70, 56}, {-35, 67}, {0, 70}, {35, 67}, {70, 56}, {105, 36}
    };
    const float tilt = -0.35f;
    const float ct = cosf(tilt), st = sinf(tilt);
    const float a = angleDeg * 0.0174533f;
    const float ca = cosf(a), sa = sinf(a);
    const float R = 18.0f, CX_OFF = 11.0f, HALF_T = 4.0f;

    /* 1. 前后两层 3D 双圆轮廓（z = -4 与 z = +4，形成 8px 立体厚度） */
    for (int8_t side = -1; side <= 1; side += 2) {
        float ox = (float)side * CX_OFF;
        for (int8_t f = -1; f <= 1; f += 2) {
            float z = (float)f * HALF_T;
            int16_t x0 = 0, y0 = 0, xp = 0, yp = 0;
            for (uint8_t i = 0; i < 16; i++) {
                float x = ox + R * ((int8_t)pgm_read_byte(&C16[i][0]) * 0.01f);
                float y =      R * ((int8_t)pgm_read_byte(&C16[i][1]) * 0.01f);
                float rx = x * ca + z * sa;
                float rz = -x * sa + z * ca;
                float ry = y * ct - rz * st;
                int16_t sx = 64 + (int16_t)(rx + (rx >= 0 ? 0.5f : -0.5f));
                int16_t sy = cy + (int16_t)(ry + (ry >= 0 ? 0.5f : -0.5f));
                if (i == 0) { x0 = sx; y0 = sy; }
                else        { oled_draw_line(xp, yp, sx, sy); }
                xp = sx; yp = sy;
            }
            oled_draw_line(xp, yp, x0, y0);
        }

        /* 2. 外轮廓厚度连接棱（每 45°，跳过落入另一圆内部的点，防止中心杂乱） */
        float otherX = -(float)side * CX_OFF;
        for (uint8_t i = 0; i < 16; i += 2) {
            float x = ox + R * ((int8_t)pgm_read_byte(&C16[i][0]) * 0.01f);
            float y =      R * ((int8_t)pgm_read_byte(&C16[i][1]) * 0.01f);
            float dx = x - otherX;
            if (dx * dx + y * y < R * R) continue;
            float rxF = x * ca + HALF_T * sa, rzF = -x * sa + HALF_T * ca, ryF = y * ct - rzF * st;
            float rxB = x * ca - HALF_T * sa, rzB = -x * sa - HALF_T * ca, ryB = y * ct - rzB * st;
            int16_t sxF = 64 + (int16_t)(rxF + (rxF >= 0 ? 0.5f : -0.5f));
            int16_t syF = cy + (int16_t)(ryF + (ryF >= 0 ? 0.5f : -0.5f));
            int16_t sxB = 64 + (int16_t)(rxB + (rxB >= 0 ? 0.5f : -0.5f));
            int16_t syB = cy + (int16_t)(ryB + (ryB >= 0 ? 0.5f : -0.5f));
            oled_draw_line(sxF, syF, sxB, syB);
        }
    }

    /* 上下两个交点处的厚度连接棱（x=0, y=±14.2） */
    for (int8_t sgn = -1; sgn <= 1; sgn += 2) {
        float y = (float)sgn * 14.2f;
        float rxF =  HALF_T * sa, ryF = y * ct - HALF_T * ca * st;
        float rxB = -HALF_T * sa, ryB = y * ct + HALF_T * ca * st;
        int16_t sxF = 64 + (int16_t)(rxF + (rxF >= 0 ? 0.5f : -0.5f));
        int16_t syF = cy + (int16_t)(ryF + (ryF >= 0 ? 0.5f : -0.5f));
        int16_t sxB = 64 + (int16_t)(rxB + (rxB >= 0 ? 0.5f : -0.5f));
        int16_t syB = cy + (int16_t)(ryB + (ryB >= 0 ? 0.5f : -0.5f));
        oled_draw_line(sxF, syF, sxB, syB);
    }

    /* 3. 中间交叠区 7 条经典横向条纹（位于 z=0 中心面，正反 360° 对称无重影） */
    for (uint8_t i = 0; i < 7; i++) {
        float y  = (int8_t)pgm_read_byte(&STRIPES[i][0]) * 0.1f;
        float hx = (int8_t)pgm_read_byte(&STRIPES[i][1]) * 0.1f;
        float rxL = -hx * ca, ryL = y * ct - hx * sa * st;
        float rxR =  hx * ca, ryR = y * ct + hx * sa * st;
        int16_t sxL = 64 + (int16_t)(rxL + (rxL >= 0 ? 0.5f : -0.5f));
        int16_t syL = cy + (int16_t)(ryL + (ryL >= 0 ? 0.5f : -0.5f));
        int16_t sxR = 64 + (int16_t)(rxR + (rxR >= 0 ? 0.5f : -0.5f));
        int16_t syR = cy + (int16_t)(ryR + (ryR >= 0 ? 0.5f : -0.5f));
        oled_draw_line(sxL, syL, sxR, syR);
    }
}


/* 与主程序 ShowP 同款：PROGMEM 字符串拷到 RAM 再显示（本模块专用） */
static void CreditShowP(void)
{
    char b[20];
    strncpy_P(b, PSTR("Design by X__X"), sizeof(b) - 1); b[sizeof(b) - 1] = '\0';
    oled_show_string(22, 55, b, &oled_font_6x8);
}

/* 开机底部小字幕布动画："|" -> "|Design by X__X|" -> "|"，hw 为左右半宽（像素） */
void DrawBootCredit(int16_t hw)
{
    const int16_t cx = 63;                     /* "Design by X__X" 位于 x=22..104，视觉中心 x=63 */
    if (hw <= 0) {
        oled_draw_line(cx, 55, cx, 62);
        return;
    }
    CreditShowP();
    int16_t xL = cx - hw;
    int16_t xR = cx + hw;
    if (xL > 0)   oled_clear_area(0, 54, (uint8_t)xL, 10, 0);
    if (xR < 127) oled_clear_area(xR + 1, 54, (uint8_t)(127 - xR), 10, 0);
    oled_draw_line(xL, 55, xL, 62);
    oled_draw_line(xR, 55, xR, 62);
}

/*
 * oled_drv.c —— SSD1306/SSD1312 协议层驱动实现（纯 C）
 *
 * 基础图元与显存模型承自江协科技 OLED 驱动 V2.0（经 Arduino 版实测验证）；
 * 圆角区域清/反色为行式快速实现（逐行收边，避免逐像素测距）；
 * 裁剪文字由 Tem_OLED_Key V2 弹窗滑动文字的写法 generalize 而来。
 * 窗口更新：每个图元顺带标记脏页的脏列区间，oled_update 只发脏区。
 */
#include <string.h>
#include "oled_drv.h"
#include "ui_port.h"

#define CTRL_CMD   0x00
#define CTRL_DATA  0x40

static uint8_t  fb[OLED_PAGES][UI_OLED_WIDTH];
static uint8_t  dirty[OLED_PAGES];              /* 1 = 该页有脏列 */
static uint8_t  dcol0[OLED_PAGES], dcol1[OLED_PAGES];
static int16_t  y_off = 0;

/* ---------------- 脏区标记 ---------------- */
static void mark(uint8_t page, int16_t c0, int16_t c1)
{
    if (page >= OLED_PAGES) return;
    if (c0 < 0) c0 = 0;
    if (c1 > UI_OLED_WIDTH - 1) c1 = UI_OLED_WIDTH - 1;
    if (c0 > c1) return;
    if (!dirty[page]) {
        dirty[page] = 1; dcol0[page] = (uint8_t)c0; dcol1[page] = (uint8_t)c1;
    } else {
        if (c0 < dcol0[page]) dcol0[page] = (uint8_t)c0;
        if (c1 > dcol1[page]) dcol1[page] = (uint8_t)c1;
    }
}

uint8_t *oled_buffer(void) { return &fb[0][0]; }

void oled_dirty_page(uint8_t page, uint8_t col0, uint8_t col1) { mark(page, col0, col1); }
void oled_dirty_all(void)
{
    uint8_t p;
    for (p = 0; p < OLED_PAGES; p++) mark(p, 0, UI_OLED_WIDTH - 1);
}

/* ---------------- I2C 协议层 ---------------- */
static void icmd(const uint8_t *cmds, uint8_t n)
{
    ui_port_i2c_write((uint8_t)UI_OLED_ADDR, CTRL_CMD, cmds, n);
}
static void icmd2(uint8_t c, uint8_t v)
{
    uint8_t b[2]; b[0] = c; b[1] = v; icmd(b, 2);
}
static void set_cursor(uint8_t page, uint8_t col)
{
    uint8_t b[3];
    b[0] = (uint8_t)(0xB0 | page);
    b[1] = (uint8_t)(0x10 | ((col & 0xF0) >> 4));
    b[2] = (uint8_t)(0x00 | (col & 0x0F));
    icmd(b, 3);
}

/* ---------------- 初始化 ----------------
 * SSD1306 序列与原驱动实测版一致（D5 80 / A8 / D3 / 40 / A1 / C8 /
 * DA 12 / 81 CF / D9 F1 / DB 30 / A4 / A6 / 8D 14 / AF），1306 上电
 * 默认即页寻址模式，原驱动不发 20h 命令，此处保持。
 * SSD1312 差异（据 SSD1312 数据手册 Rev 1.0 与模块厂商示例核对）：
 * DA 10（Table 2-3 默认 Case 5）、D9 22、DB 20、AD 40（外部 IREF，
 * 复位默认即外部，此处显式写死）、20 02（显式页寻址，1312 必须确认）、
 * 8D 12（充电泵 7.5V 模式；12/52/72/92 为不同输出模式，10 为关闭）。 */
void oled_init(void)
{
    uint8_t c;
    c = 0xAE; icmd(&c, 1);                                   /* 显示关 */
    icmd2(0xD5, 0x80);                                       /* 时钟分频 */
    icmd2(0xA8, (uint8_t)(UI_OLED_HEIGHT - 1));              /* 多路复用率 */
    icmd2(0xD3, 0x00);                                       /* 显示偏移 */
    c = 0x40; icmd(&c, 1);                                   /* 起始行 */
#if UI_OLED_ROTATE180
    c = 0xA0; icmd(&c, 1);                                   /* SEG 重映射（左右） */
    c = 0xC0; icmd(&c, 1);                                   /* COM 扫描（上下） */
#else
    c = 0xA1; icmd(&c, 1);
    c = 0xC8; icmd(&c, 1);
#endif
#if UI_OLED_CHIP == UI_CHIP_SSD1312
    icmd2(0xDA, 0x10);                                       /* SEG 引脚配置 */
    icmd2(0x81, (uint8_t)UI_OLED_CONTRAST);
    icmd2(0xD9, 0x22);                                       /* 预充电 */
    icmd2(0xDB, 0x20);                                       /* VCOMH */
    c = 0xA4; icmd(&c, 1);
    c = 0xA6; icmd(&c, 1);
    icmd2(0xAD, (uint8_t)UI_SSD1312_IREF_BYTE);              /* IREF 选择 */
    icmd2(0x20, 0x02);                                       /* 页寻址模式 */
    icmd2(0x8D, (uint8_t)UI_SSD1312_PUMP_MODE);              /* 充电泵开 */
#else
    icmd2(0xDA, 0x12);
    icmd2(0x81, (uint8_t)UI_OLED_CONTRAST);
    icmd2(0xD9, 0xF1);
    icmd2(0xDB, 0x30);
    c = 0xA4; icmd(&c, 1);
    c = 0xA6; icmd(&c, 1);
    icmd2(0x8D, 0x14);                                       /* 充电泵开 */
#endif
    c = 0xAF; icmd(&c, 1);                                   /* 显示开 */
    oled_clear();
    oled_update_all();
}

/* ---------------- 发送 ---------------- */
void oled_update(void)
{
    uint8_t p;
    for (p = 0; p < OLED_PAGES; p++) {
        if (!dirty[p]) continue;
        set_cursor(p, dcol0[p]);
        ui_port_i2c_write((uint8_t)UI_OLED_ADDR, CTRL_DATA,
                          &fb[p][dcol0[p]], (uint16_t)(dcol1[p] - dcol0[p] + 1));
        dirty[p] = 0;
    }
}

void oled_update_all(void)
{
    uint8_t p;
    for (p = 0; p < OLED_PAGES; p++) {
        set_cursor(p, 0);
        ui_port_i2c_write((uint8_t)UI_OLED_ADDR, CTRL_DATA, fb[p], UI_OLED_WIDTH);
        dirty[p] = 0;
    }
}

/* ---------------- 图元 ---------------- */
void oled_set_y_offset(int16_t off) { y_off = off; }

void oled_clear(void)
{
    memset(fb, 0, sizeof(fb));
    oled_dirty_all();
}

static void plot_raw(int16_t x, int16_t y)   /* 不带 y_off 的内部打点 */
{
    if (x < 0 || x >= UI_OLED_WIDTH || y < 0 || y >= UI_OLED_HEIGHT) return;
    fb[y >> 3][x] |= (uint8_t)(1u << (y & 7));
    mark((uint8_t)(y >> 3), x, x);
}

void oled_draw_point(int16_t x, int16_t y)
{
    plot_raw(x, (int16_t)(y + y_off));
}

uint8_t oled_get_point(int16_t x, int16_t y)
{
    if (x < 0 || x >= UI_OLED_WIDTH || y < 0 || y >= UI_OLED_HEIGHT) return 0;
    return (fb[y >> 3][x] >> (y & 7)) & 1u;
}

void oled_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    /* Bresenham（承原驱动实现）：横/竖线直画，斜线变换到第一象限 0~45° */
    int16_t x, y, dx, dy, d, incrE, incrNE, temp;
    uint8_t yflag = 0, xyflag = 0;

    if (y0 == y1) {
        if (x0 > x1) { temp = x0; x0 = x1; x1 = temp; }
        for (x = x0; x <= x1; x++) oled_draw_point(x, y0);
        return;
    }
    if (x0 == x1) {
        if (y0 > y1) { temp = y0; y0 = y1; y1 = temp; }
        for (y = y0; y <= y1; y++) oled_draw_point(x0, y);
        return;
    }
    if (x0 > x1) {
        temp = x0; x0 = x1; x1 = temp;
        temp = y0; y0 = y1; y1 = temp;
    }
    if (y0 > y1) { y0 = -y0; y1 = -y1; yflag = 1; }
    if (y1 - y0 > x1 - x0) {
        temp = x0; x0 = y0; y0 = temp;
        temp = x1; x1 = y1; y1 = temp;
        xyflag = 1;
    }
    dx = x1 - x0; dy = y1 - y0;
    incrE = 2 * dy; incrNE = 2 * (dy - dx); d = 2 * dy - dx;
    x = x0; y = y0;
    for (;;) {
        int16_t px = x, py = y;
        if (xyflag) { temp = px; px = py; py = temp; }
        if (yflag) py = -py;
        oled_draw_point(px, py);
        if (x == x1) break;
        if (d < 0) { d += incrE; x++; }
        else       { d += incrNE; x++; y++; }
    }
}

/* 圆角区域行式实现（raw 版本不加 y_off；公开版加）：
 * 逐行按 dy 计算左右收边 trim，一次处理整行，避免逐像素测距。
 * op: 0=清零 1=反色 2=置一（填充） */
static void area_raw(int16_t X, int16_t Y, uint8_t W, uint8_t H, uint8_t radius, uint8_t op)
{
    int16_t x_end = X + W, y_end = Y + H;
    int16_t y_start, y_limit, j;
    uint8_t max_radius;

    if (X >= UI_OLED_WIDTH || Y >= UI_OLED_HEIGHT || x_end <= 0 || y_end <= 0) return;
    y_start = (Y < 0) ? 0 : Y;
    y_limit = (y_end > UI_OLED_HEIGHT) ? UI_OLED_HEIGHT : y_end;
    max_radius = (W < H) ? (uint8_t)(W >> 1) : (uint8_t)(H >> 1);
    if (radius > max_radius) radius = max_radius;

    for (j = y_start; j < y_limit; j++) {
        int16_t dy = j - Y;
        int16_t dy2 = (y_end - 1) - j;
        uint8_t trim = 0;
        int16_t x0, x1, i;
        uint8_t *row, mask;
        if (radius > 0) {
            if (dy < radius)       trim = (uint8_t)(radius - dy);
            else if (dy2 < radius) trim = (uint8_t)(radius - dy2);
        }
        x0 = X + trim; x1 = x_end - trim;
        if (x0 < 0) x0 = 0;
        if (x1 > UI_OLED_WIDTH) x1 = UI_OLED_WIDTH;
        if (x0 >= x1) continue;
        row = fb[j >> 3];
        mask = (uint8_t)(1u << (j & 7));
        if (op == 1) {
            for (i = x0; i < x1; i++) row[i] ^= mask;
        } else if (op == 2) {
            for (i = x0; i < x1; i++) row[i] |= mask;
        } else {
            uint8_t inv = (uint8_t)~mask;
            for (i = x0; i < x1; i++) row[i] &= inv;
        }
        mark((uint8_t)(j >> 3), x0, (int16_t)(x1 - 1));
    }
}

void oled_clear_area(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t radius)
{
    area_raw(x, (int16_t)(y + y_off), w, h, radius, 0);
}
void oled_reverse_area(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t radius)
{
    area_raw(x, (int16_t)(y + y_off), w, h, radius, 1);
}
void oled_fill_area(int16_t x, int16_t y, uint8_t w, uint8_t h)
{
    area_raw(x, (int16_t)(y + y_off), w, h, 0, 2);
}

void oled_draw_image(int16_t X, int16_t Y, uint8_t Width, uint8_t Height, const uint8_t *Image)
{
    uint8_t i, j;
    int16_t Page, Shift;
    Y = (int16_t)(Y + y_off);

    area_raw(X, Y, Width, Height, 0, 0);        /* 先清底（与原 ShowImage 一致） */
    for (j = 0; j < (uint8_t)((Height - 1) / 8 + 1); j++) {
        for (i = 0; i < Width; i++) {
            uint8_t byte;
            if (X + i < 0 || X + i >= UI_OLED_WIDTH) continue;
            Page = Y / 8; Shift = Y % 8;
            if (Y < 0) { Page -= 1; Shift += 8; }
            byte = OLED_MEM_READ(&Image[j * Width + i]);
            if (Page + j >= 0 && Page + j < OLED_PAGES) {
                fb[Page + j][X + i] |= (uint8_t)(byte << Shift);
                mark((uint8_t)(Page + j), (int16_t)(X + i), (int16_t)(X + i));
            }
            if (Shift != 0 && Page + j + 1 >= 0 && Page + j + 1 < OLED_PAGES) {
                fb[Page + j + 1][X + i] |= (uint8_t)(byte >> (8 - Shift));
                mark((uint8_t)(Page + j + 1), (int16_t)(X + i), (int16_t)(X + i));
            }
        }
    }
}

/* ---------------- 文字 ---------------- */
static const uint8_t *glyph_of(const oled_font_t *font, char ch)
{
    if (ch < ' ' || ch > '~') ch = ' ';
    return font->data + (uint16_t)(ch - ' ') * font->w * (font->h / 8);
}

void oled_show_char(int16_t x, int16_t y, char ch, const oled_font_t *font)
{
    oled_draw_image(x, y, font->w, font->h, glyph_of(font, ch));
}

void oled_show_string(int16_t x, int16_t y, const char *str, const oled_font_t *font)
{
    while (*str) {
        oled_show_char(x, y, *str++, font);
        x = (int16_t)(x + font->w);
    }
}

void oled_draw_text_clipped(int16_t x, int16_t y, const char *str,
                            const oled_font_t *font, int16_t clip_x0, int16_t clip_x1)
{
    uint8_t ci;
    y = (int16_t)(y + y_off);
    for (ci = 0; str[ci] != '\0'; ci++) {
        const uint8_t *glyph = glyph_of(font, str[ci]);
        uint8_t col, r, bit;
        for (col = 0; col < font->w; col++) {
            int16_t px = (int16_t)(x + ci * font->w + col);
            if (px < clip_x0 || px > clip_x1) continue;
            if (px < 0 || px >= UI_OLED_WIDTH) continue;
            for (r = 0; r < font->h / 8; r++) {
                uint8_t byte = OLED_FONT_READ(&glyph[r * font->w + col]);
                for (bit = 0; bit < 8; bit++) {
                    if (byte & (1u << bit)) plot_raw(px, (int16_t)(y + r * 8 + bit));
                }
            }
        }
    }
}

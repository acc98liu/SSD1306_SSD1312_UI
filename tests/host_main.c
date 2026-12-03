/*
 * host_main.c —— 主机端桩测试（非库文件）：用假 port 捕获 I2C 字节流，
 * 验证初始化序列、窗口更新数据量、裁剪文字不越界。
 * 编译：gcc -std=c99 -Wall -Wextra -I src src/oled_drv.c src/oled_font.c tests/host_main.c
 * 两种芯片各编译一次：-DUI_OLED_CHIP=1 / =2
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "oled_drv.h"

static uint8_t  cap_cmd[8192]; static int cap_cmd_n;
static uint8_t  cap_dat[8192]; static int cap_dat_n;
static int      cap_calls;

void ui_port_i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t len)
{
    (void)addr7;
    cap_calls++;
    if (ctrl == 0x00) { memcpy(cap_cmd + cap_cmd_n, data, len); cap_cmd_n += len; }
    else              { memcpy(cap_dat + cap_dat_n, data, len); cap_dat_n += len; }
}

static int cmd_contains(uint8_t a, uint8_t b)
{
    int i;
    for (i = 0; i + 1 < cap_cmd_n; i++)
        if (cap_cmd[i] == a && cap_cmd[i + 1] == b) return 1;
    return 0;
}

int main(void)
{
    /* --- 初始化序列 --- */
    oled_init();
#if UI_OLED_CHIP == UI_CHIP_SSD1312
    assert(cmd_contains(0x8D, 0x12));   /* 充电泵 7.5V 模式 */
    assert(cmd_contains(0xDA, 0x10));   /* SEG 引脚默认配置 */
    assert(cmd_contains(0xAD, 0x40));   /* 外部 IREF */
    assert(cmd_contains(0x20, 0x02));   /* 页寻址 */
    printf("SSD1312 init OK (%d cmd bytes)\n", cap_cmd_n);
#else
    assert(cmd_contains(0x8D, 0x14));   /* 充电泵开 */
    assert(cmd_contains(0xDA, 0x12));
    assert(cmd_contains(0xD9, 0xF1));
    printf("SSD1306 init OK (%d cmd bytes)\n", cap_cmd_n);
#endif

    /* --- 窗口更新：画一个点只发 1 字节数据 --- */
    cap_dat_n = 0; cap_calls = 0;
    oled_clear();
    oled_update();                       /* 清屏后全脏，发满一帧 */
    assert(cap_dat_n == 1024);
    cap_dat_n = 0;
    oled_draw_point(10, 10);
    oled_update();
    assert(cap_dat_n == 1);              /* 窗口更新生效 */
    printf("windowed update OK (1 byte for 1 point)\n");

    /* --- 裁剪文字不越界：clip [20,40]，文字从 x=10 画 --- */
    oled_clear(); oled_update();
    oled_draw_text_clipped(10, 0, "HELLO", &oled_font_8x16, 20, 40);
    {
        uint8_t *b = oled_buffer();
        int x, p, any = 0;
        for (p = 0; p < 2; p++)
            for (x = 0; x < 128; x++) {
                if (b[p * 128 + x]) { assert(x >= 20 && x <= 40); any = 1; }
            }
        assert(any);
    }
    printf("clipped text OK\n");

    /* --- 基本图元冒烟 --- */
    oled_clear();
    oled_draw_line(0, 0, 127, 63);
    oled_draw_line(0, 63, 127, 0);
    oled_reverse_area(10, 10, 40, 20, 2);
    oled_show_string(0, 40, "SSD1312 UI", &oled_font_6x8);
    oled_update();
    printf("smoke OK, total port calls=%d\n", cap_calls);
    printf("ALL PASS (chip=%d)\n", UI_OLED_CHIP);
    return 0;
}

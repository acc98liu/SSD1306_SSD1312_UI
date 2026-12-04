/*
 * tem_oled_key.ino —— 回归示例：Tem_OLED_Key（V2）改造为 SSD1306_SSD1312_UI 库应用
 *
 * 原工程（github.com/acc98liu/Tem_OLED_Key）把页面管理、列表、弹窗、
 * 过渡、待机全写在主程序里；本示例把同样的行为逐项改用本库实现：
 *   页面   = ui_page_t（总览/菜单/设置/详情/开机/待机）
 *   列表   = ui_list_t（菜单 4 项、设置 5 项，文字回调实时拼值）
 *   弹窗   = ui_value_popup_t（Mode/Font/Frame/Standby 四参数共用一个
 *            实例、按 curParam 分发）+ ui_check_popup_t（传感器开关）
 *   待机   = ui_set_standby（5s/10s/30s/OFF，核心负责进出与吞键）
 *   帧率   = ui_set_idle_frame_ticks（Frame 设置 20/40/80ms -> 1/2/4 拍）
 *   开机   = 启动页 tick 按节拍推进原 BootAnim 的时序（0.4s 定格、
 *            1.35s smoothstep+PD 旋转、三段幕布字幕、0.15s 收尾定格）
 * 传感器与控制逻辑（DHT11/PIR/光敏/蜂鸣器/四路 LED）与原版一致，
 * 动画期间暂停采样（原版结论）也在 loop 里保持。
 *
 * 与原版的唯一实现差异（行为等价）：开机动画原版在 setup 里阻塞
 * 跑完，本示例改为页面化节拍驱动。传输层与原版相同——A4/A5 软件
 * I2C 快速驱动（开漏 DDR 翻转），只是这次它写在 port 里（实测：
 * 若改用 Wire 库，其缓冲与对象要多占约 200 B SRAM，本应用在
 * 2 KB 的 Uno 上会超限——这也是"传输归 port、库不感知"的现实注脚）。
 *
 * 引脚（与原工程一致）：OLED A4/A5；KEY1=D2（键0）KEY2=D9（键1）；
 * DHT11=D3，PIR=D4，光敏=A0，LED 黄/红/蓝/绿=D5/D6/D7/D8，蜂鸣器=D10。
 * 键位：键0 单击=上，键1 单击=下，键1 长按=确认，键0 长按=返回。
 * 配置：芯片选择在库的 ui_config.h（或编译参数 -DUI_OLED_CHIP=1）；
 * AVR 字库 Flash 存放按 ui_config.h 的说明启用（取消三行注释，
 * 或用编译参数注入），详见 arduino_uno 示例 README。
 */

#include <Arduino.h>
#include <DHT.h>
#include <stdio.h>
#include <string.h>

#include "ui_port.h"
#include "oled_drv.h"
#include "oled_font.h"
#include "ui_core.h"
#include "ui_widgets.h"
#include "CubeAnim_lib.h"

/* ================= 引脚 ================= */
#define KEY1_PIN   2
#define KEY2_PIN   9
#define DHT_PIN    3
#define PIR_PIN    4
#define LIGHT_PIN  A0
#define LED_LAMP   5
#define LED_HEAT   6
#define LED_COOL   7
#define LED_ALM    8
#define BUZZER_PIN 10

/* ================= port 实现 =================
 * 软件 I2C 快速驱动（与原工程 OLED 驱动同款）：A4=SDA(PC4)、
 * A5=SCL(PC5)，PORT 位恒 0、只翻 DDR 实现开漏输出，实测整帧
 * 约 34 ms。地址字节 = addr7<<1（库传 7 位地址 0x3C -> 0x78）。 */
#define I2C_SDA_MASK 0x10
#define I2C_SCL_MASK 0x20

static void i2c_start(void)
{
    DDRC &= (uint8_t)~I2C_SDA_MASK;   /* SDA 释放为高 */
    DDRC &= (uint8_t)~I2C_SCL_MASK;   /* SCL 释放为高 */
    DDRC |= I2C_SDA_MASK;             /* SDA 拉低：起始 */
    DDRC |= I2C_SCL_MASK;             /* SCL 拉低：占用总线 */
}
static void i2c_stop(void)
{
    DDRC |= I2C_SDA_MASK;             /* SDA 拉低 */
    DDRC &= (uint8_t)~I2C_SCL_MASK;   /* SCL 释放为高 */
    DDRC &= (uint8_t)~I2C_SDA_MASK;   /* SDA 释放：终止 */
}
static void i2c_send(uint8_t byte)
{
    uint8_t i;
    for (i = 0; i < 8; i++) {
        if (byte & (0x80 >> i)) DDRC &= (uint8_t)~I2C_SDA_MASK;
        else                    DDRC |= I2C_SDA_MASK;
        DDRC &= (uint8_t)~I2C_SCL_MASK;   /* SCL 高，从机读 */
        DDRC |= I2C_SCL_MASK;             /* SCL 低，下一位 */
    }
    DDRC &= (uint8_t)~I2C_SCL_MASK;       /* 第 9 个时钟，不处理应答 */
    DDRC |= I2C_SCL_MASK;
}

void ui_port_i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t len)
{
    uint16_t i;
    i2c_start();
    i2c_send((uint8_t)(addr7 << 1));
    i2c_send(ctrl);
    for (i = 0; i < len; i++) i2c_send(data[i]);
    i2c_stop();
}

uint8_t ui_port_key_pressed(uint8_t idx)
{
    return (digitalRead(idx == 0 ? KEY1_PIN : KEY2_PIN) == LOW) ? 1 : 0;
}

/* ================= 应用状态 ================= */
static DHT dht(DHT_PIN, DHT11);

enum Mode { NORMAL, FORCE_PEOPLE, FORCE_NOPEOPLE };
static uint8_t runMode = NORMAL;
static const oled_font_t *uiFont = &oled_font_8x16;   /* Font 设置 */
static uint16_t frameMs = 40;                          /* Frame 设置（默认 25FPS 同原版） */
static uint8_t standbySel = 1;                         /* 0=5s 1=10s 2=30s 3=OFF */
static uint8_t enDHT = 1, enPIR = 1, enLight = 1, enBuzzer = 1;

static float temp, hum;
static uint8_t dhtOk;
static int lightVal;
static uint8_t pirReal, pirSeen, hasPeople;
static uint8_t outLight, outHeat, outCool, outHum;
static unsigned long lastMotionMs, buzzUntilMs;
static uint8_t pirPrev;

static int8_t detSel;                                  /* 详情页：0=DHT 1=光敏 2=PIR */
static uint8_t curParam;                               /* 参数弹窗：0=Mode 1=Font 2=Frame 3=Standby */

/* PROGMEM 字符串显示（原 ShowP 同款） */
static void showP(int16_t x, int16_t y, const char *ps, const oled_font_t *f)
{
    char b[28];
    strncpy_P(b, ps, sizeof(b) - 1); b[sizeof(b) - 1] = '\0';
    oled_show_string(x, y, b, f);
}

/* 页面对象前置声明（跨页面跳转用；定义在各自章节，非 static 以便互引） */
extern const ui_page_t boot_page, overview_page, menu_page, set_page,
                       detail_page, standby_page;

/* ================= 列表（菜单 / 设置） ================= */
static ui_list_t menuList, setList;

static void menu_text(uint8_t i, char *buf, uint8_t n)
{
    if (i == 0) snprintf_P(buf, n, PSTR("Settings"));
    else if (i == 1) snprintf_P(buf, n, PSTR("DHT11"));
    else if (i == 2) snprintf_P(buf, n, PSTR("Light - AO"));
    else snprintf_P(buf, n, PSTR("PIR Motion"));
}

static void standby_text(char *buf, uint8_t n)
{
    snprintf_P(buf, n, PSTR("%s"), standbySel == 0 ? "5s" : standbySel == 1 ? "10s" : standbySel == 2 ? "30s" : "OFF");
}
static void set_text(uint8_t i, char *buf, uint8_t n)
{
    if (i == 0) snprintf_P(buf, n, PSTR("Sensors >>"));
    else if (i == 1) snprintf_P(buf, n, PSTR("Mode: %s"), runMode == NORMAL ? "NORMAL" : (runMode == FORCE_PEOPLE ? "FORCE-P" : "FORCE-N"));
    else if (i == 2) snprintf_P(buf, n, PSTR("Font: %s"), (uiFont == &oled_font_8x16) ? "LARGE" : "SMALL");
    else if (i == 3) snprintf_P(buf, n, PSTR("Frame: %s"), frameMs == 20 ? "50FPS" : (frameMs == 40 ? "25FPS" : "12FPS"));
    else { char sb[6]; standby_text(sb, sizeof(sb)); snprintf_P(buf, n, PSTR("Standby: %s"), sb); }
}

static void lists_init(void)                 /* 字体切换时重建（保留选中项） */
{
    int8_t m = menuList.sel, s = setList.sel;
    ui_list_init(&menuList, uiFont, 4, menu_text, 0);
    ui_list_init(&setList, uiFont, 5, set_text, 0);
    menuList.sel = m; setList.sel = s;
    ui_list_snap(&menuList);
    ui_list_snap(&setList);
}

/* ================= 弹窗 ================= */
static void param_value_text(char *buf, uint8_t n)
{
    if (curParam == 0) snprintf_P(buf, n, PSTR("%s"), runMode == NORMAL ? "NORMAL" : (runMode == FORCE_PEOPLE ? "FORCE-P" : "FORCE-N"));
    else if (curParam == 1) snprintf_P(buf, n, PSTR("%s"), (uiFont == &oled_font_8x16) ? "LARGE" : "SMALL");
    else if (curParam == 2) snprintf_P(buf, n, PSTR("%s"), frameMs == 20 ? "50FPS" : (frameMs == 40 ? "25FPS" : "12FPS"));
    else standby_text(buf, n);
}

static void apply_standby(void)
{
    static const uint16_t ticks[3] = { 250, 500, 1500 };   /* 5s/10s/30s @20ms */
    if (standbySel >= 3) ui_set_standby(0, 0);
    else ui_set_standby(&standby_page, ticks[standbySel]);
}

static void param_adjust(int8_t dir)
{
    if (curParam == 0) {
        int8_t m = (int8_t)runMode + dir;
        if (m > 2) m = 0; if (m < 0) m = 2;
        runMode = (uint8_t)m;
    } else if (curParam == 1) {
        uiFont = (uiFont == &oled_font_8x16) ? &oled_font_6x8 : &oled_font_8x16;
        lists_init();
    } else if (curParam == 2) {
        if (dir > 0) frameMs = (frameMs == 20) ? 40 : (frameMs == 40) ? 80 : 20;
        else         frameMs = (frameMs == 20) ? 80 : (frameMs == 40) ? 20 : 40;
        ui_set_idle_frame_ticks((uint8_t)(frameMs / 20));
    } else {
        int8_t s = (int8_t)standbySel + dir;
        if (s > 3) s = 0; if (s < 0) s = 3;
        standbySel = (uint8_t)s;
        apply_standby();
        ui_activity();                       /* 改完设置重新计时（原版同款） */
    }
}
static ui_value_popup_t paramPop;

static const char *param_name(void)   /* 返回 RAM 字面量：控件按普通字符串读 */
{
    return curParam == 0 ? "Mode" : curParam == 1 ? "Font" : curParam == 2 ? "Frame" : "Standby";
}

static void chk_text(uint8_t i, char *buf, uint8_t n)
{
    if (i == 0) snprintf_P(buf, n, PSTR("DHT11 : %s"), enDHT ? "ON" : "OFF");
    else if (i == 1) snprintf_P(buf, n, PSTR("PIR   : %s"), enPIR ? "ON" : "OFF");
    else if (i == 2) snprintf_P(buf, n, PSTR("Light : %s"), enLight ? "ON" : "OFF");
    else snprintf_P(buf, n, PSTR("Buzzer: %s"), enBuzzer ? "ON" : "OFF");
}
static void chk_toggle(uint8_t i)
{
    if (i == 0) enDHT = !enDHT;
    else if (i == 1) enPIR = !enPIR;
    else if (i == 2) enLight = !enLight;
    else enBuzzer = !enBuzzer;
}
static ui_check_popup_t chkPop;

/* ================= 页面：开机 ================= */
static uint16_t bootTickCnt;
static float bootAngle, bootPrevErr;
static int16_t bootHW;
static void boot_enter(void)
{
    bootTickCnt = 0;
    bootAngle = BOOT_A0;
    bootPrevErr = 0;
    bootHW = 0;
}
static uint8_t boot_tick(void)
{
    unsigned long el = (unsigned long)bootTickCnt * 20UL;   /* 名义毫秒 */
    bootTickCnt++;
    if (el < 400) { bootHW = 0; return 1; }                 /* 定格 0.4s */
    unsigned long r = el - 400;
    float u = (r >= 1350) ? 1.0f : (float)r / 1350.0f;
    float s = u * u * (3.0f - 2.0f * u);
    float target = BOOT_A0 + (BOOT_A1 - BOOT_A0) * s;
    float err = target - bootAngle;
    float step = 0.38f * err + 0.08f * (err - bootPrevErr);
    if (step > 22.0f) step = 22.0f;
    if (step < -22.0f) step = -22.0f;
    bootPrevErr = err;
    bootAngle += step;
    if (r >= 1350 && err < 2.5f && err > -2.5f) bootAngle = BOOT_A1;
    if (r < 350) {
        float p = (float)r / 350.0f, inv = 1.0f - p;
        bootHW = (int16_t)(43.0f * (1.0f - inv * inv * inv) + 0.5f);
    } else if (r < 1250) {
        float p = (float)(r - 350) / 900.0f;
        bootHW = 43 + (int16_t)(2.0f * sinf(p * 3.1415926f) + 0.5f);
    } else if (r < 1600) {
        float p = (float)(r - 1250) / 350.0f;
        bootHW = (int16_t)(43.0f * (1.0f - p * p * p) + 0.5f);
    } else bootHW = 0;
    /* 结束：到达终角且幕布收完（r>=1600）后再定格 0.15s（r>=1750）切页；
     * r>2250 为绝对兜底（原版 2100ms 兜底 + 定格余量），绝不卡住开机 */
    if ((bootAngle >= BOOT_A1 - 0.1f && r >= 1750) || r > 2250)
        ui_switch(&overview_page);
    return 1;
}
static void boot_draw(void)
{
    DrawCubeEx(bootAngle, 24, 16);
    DrawBootCredit(bootHW);
}
const ui_page_t boot_page = { boot_draw, boot_tick, 0, boot_enter };

/* ================= 页面：总览 ================= */
static void fmt_temp_hum(char *buf, uint8_t n)
{
    if (!enDHT) { snprintf_P(buf, n, PSTR("DHT OFF")); return; }
    if (!dhtOk) { snprintf_P(buf, n, PSTR("DHT ERROR")); return; }
    int t10 = (int)(temp * 10 + (temp >= 0 ? 0.5f : -0.5f));
    int h10 = (int)(hum * 10 + 0.5f);
    snprintf_P(buf, n, PSTR("%d.%dC %d.%d%%"), t10 / 10, (t10 < 0 ? -t10 : t10) % 10, h10 / 10, h10 % 10);
}
static void overview_draw(void)
{
    char buf[28];
    if (uiFont == &oled_font_8x16) {
        showP(0, 0, (runMode == NORMAL ? PSTR("NORMAL") : (runMode == FORCE_PEOPLE ? PSTR("FORCE PEOPLE") : PSTR("FORCE NOPEOPLE"))), uiFont);
        snprintf_P(buf, sizeof(buf), PSTR("People: %s"), hasPeople ? "YES" : "NO");
        oled_show_string(0, 16, buf, uiFont);
        if (enLight) snprintf_P(buf, sizeof(buf), PSTR("Light: %d %s"), lightVal, (lightVal > 400) ? "DARK" : "BRIGHT");
        else snprintf_P(buf, sizeof(buf), PSTR("Light: OFF"));
        oled_show_string(0, 32, buf, uiFont);
        fmt_temp_hum(buf, sizeof(buf));
        oled_show_string(0, 48, buf, uiFont);
    } else {
        showP(0, 0, (runMode == NORMAL ? PSTR("NORMAL MODE") : (runMode == FORCE_PEOPLE ? PSTR("FORCE PEOPLE") : PSTR("FORCE NOPEOPLE"))), uiFont);
        snprintf_P(buf, sizeof(buf), PSTR("People: %s (PIR %s)"), hasPeople ? "YES" : "NO", enPIR ? (pirReal ? "MOTION" : "idle") : "OFF");
        oled_show_string(0, 8, buf, uiFont);
        if (enLight) snprintf_P(buf, sizeof(buf), PSTR("Light : %4d %s"), lightVal, (lightVal > 400) ? "DARK" : "BRIGHT");
        else snprintf_P(buf, sizeof(buf), PSTR("Light : OFF"));
        oled_show_string(0, 16, buf, uiFont);
        if (enDHT && dhtOk) {
            int t10 = (int)(temp * 10 + (temp >= 0 ? 0.5f : -0.5f));
            int h10 = (int)(hum * 10 + 0.5f);
            snprintf_P(buf, sizeof(buf), PSTR("Temp  : %d.%d C"), t10 / 10, (t10 < 0 ? -t10 : t10) % 10);
            oled_show_string(0, 24, buf, uiFont);
            snprintf_P(buf, sizeof(buf), PSTR("Hum   : %d.%d %%"), h10 / 10, h10 % 10);
            oled_show_string(0, 32, buf, uiFont);
        } else {
            showP(0, 24, enDHT ? PSTR("Temp  : ERROR") : PSTR("Temp  : OFF"), uiFont);
            showP(0, 32, enDHT ? PSTR("Hum   : ERROR") : PSTR("Hum   : OFF"), uiFont);
        }
        snprintf_P(buf, sizeof(buf), PSTR("LED L:%d H:%d C:%d A:%d"), outLight, outHeat, outCool, outHum);
        oled_show_string(0, 40, buf, uiFont);
        showP(0, 56, PSTR("OK: Menu"), uiFont);
    }
}
static void overview_key(uint8_t key, ui_key_event_t ev)
{
    if (key == 1 && ev == UI_KEY_LONG) ui_switch(&menu_page);
}
const ui_page_t overview_page = { overview_draw, 0, overview_key, 0 };

/* ================= 页面：菜单 / 设置（列表） ================= */
static void menu_draw(void) { ui_list_draw(&menuList); }
static uint8_t menu_tick(void) { return ui_list_tick(&menuList); }
static void menu_key(uint8_t key, ui_key_event_t ev)
{
    if (ui_list_key(&menuList, key, ev)) return;
    if (ev != UI_KEY_LONG) return;
    if (key == 1) {
        if (menuList.sel == 0) ui_switch(&set_page);
        else { detSel = (int8_t)(menuList.sel - 1); ui_switch(&detail_page); }
    } else if (key == 0) ui_switch(&overview_page);
}
const ui_page_t menu_page = { menu_draw, menu_tick, menu_key, 0 };

static void set_draw(void) { ui_list_draw(&setList); }
static uint8_t set_tick(void) { return ui_list_tick(&setList); }
static void set_key(uint8_t key, ui_key_event_t ev)
{
    if (ui_list_key(&setList, key, ev)) return;
    if (ev != UI_KEY_LONG) return;
    if (key == 1) {
        if (setList.sel == 0) ui_check_popup_open(&chkPop);
        else {
            curParam = (uint8_t)(setList.sel - 1);
            paramPop.name = param_name();
            ui_value_popup_open(&paramPop);
        }
    } else if (key == 0) ui_switch(&menu_page);
}
const ui_page_t set_page = { set_draw, set_tick, set_key, 0 };

/* ================= 页面：详情 ================= */
static void detail_draw(void)
{
    char buf[28];
    showP(0, 0, detSel == 0 ? PSTR("DHT11") : detSel == 1 ? PSTR("Light - AO") : PSTR("PIR Motion"), &oled_font_8x16);
    if (detSel == 0) {
        if (!enDHT) showP(0, 16, PSTR("Sensor OFF"), &oled_font_8x16);
        else if (!dhtOk) showP(0, 16, PSTR("READ ERROR"), &oled_font_8x16);
        else {
            fmt_temp_hum(buf, sizeof(buf));
            oled_show_string(0, 16, buf, &oled_font_8x16);
            showP(0, 32, (outCool ? PSTR("Status: COOLING") : outHeat ? PSTR("Status: HEATING") : outHum ? PSTR("Status: HUM ALARM") : PSTR("Status: NORMAL")), &oled_font_6x8);
            showP(0, 40, PSTR("Heat<20 Cool>28 Hum>60"), &oled_font_6x8);
            snprintf_P(buf, sizeof(buf), PSTR("LED H:%d C:%d A:%d"), outHeat, outCool, outHum);
            oled_show_string(0, 48, buf, &oled_font_6x8);
        }
    } else if (detSel == 1) {
        if (!enLight) showP(0, 16, PSTR("Sensor OFF"), &oled_font_8x16);
        else {
            snprintf_P(buf, sizeof(buf), PSTR("AO %d"), lightVal);
            oled_show_string(0, 16, buf, &oled_font_8x16);
            showP(0, 32, ((lightVal > 400) ? PSTR("Status: DARK") : PSTR("Status: BRIGHT")), &oled_font_6x8);
            showP(0, 40, PSTR("Lamp on when AO > 400"), &oled_font_6x8);
            snprintf_P(buf, sizeof(buf), PSTR("LED Lamp: %d"), outLight);
            oled_show_string(0, 48, buf, &oled_font_6x8);
        }
    } else {
        if (!enPIR) showP(0, 16, PSTR("Sensor OFF"), &oled_font_8x16);
        else {
            showP(0, 16, (pirReal ? PSTR("MOTION") : PSTR("NO MOTION")), &oled_font_8x16);
            snprintf_P(buf, sizeof(buf), PSTR("People(final): %s"), hasPeople ? "YES" : "NO");
            oled_show_string(0, 32, buf, &oled_font_6x8);
            showP(0, 40, PSTR("Hold 10s after motion"), &oled_font_6x8);
            snprintf_P(buf, sizeof(buf), PSTR("Mode: %s"), runMode == NORMAL ? "NORMAL" : (runMode == FORCE_PEOPLE ? "FORCE-P" : "FORCE-N"));
            oled_show_string(0, 48, buf, &oled_font_6x8);
        }
    }
    showP(0, 56, PSTR("BACK: Menu"), &oled_font_6x8);
}
static void detail_key(uint8_t key, ui_key_event_t ev)
{
    if (key == 0 && ev == UI_KEY_LONG) ui_switch(&menu_page);
}
const ui_page_t detail_page = { detail_draw, 0, detail_key, 0 };

/* ================= 页面：待机 ================= */
static float standbyAngle;
static uint8_t standby_tick(void)
{
    standbyAngle += 0.72f;                 /* 36 度/秒（20ms 节拍） */
    if (standbyAngle >= 360.0f) standbyAngle -= 360.0f;
    return 1;
}
static void standby_draw(void)
{
    DrawMastercard3D(standbyAngle, 25);
    showP(22, 55, PSTR("Design by X__X"), &oled_font_6x8);
}
const ui_page_t standby_page = { standby_draw, standby_tick, 0, 0 };

/* ================= 传感器与控制（原版逻辑） ================= */
static void sample_and_control(void)
{
    unsigned long now = millis();
    if (enDHT) {
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (isnan(t) || isnan(h)) dhtOk = 0;
        else { temp = t; hum = h; dhtOk = 1; }
    }
    lightVal = analogRead(LIGHT_PIN);
    pirReal = enPIR ? (digitalRead(PIR_PIN) == HIGH) : 0;
    if (pirReal) { lastMotionMs = now; pirSeen = 1; }
    if (pirReal && !pirPrev && enBuzzer && runMode != FORCE_NOPEOPLE)
        buzzUntilMs = now + 1000;                       /* PIR 上升沿鸣 1s */
    pirPrev = pirReal;
    digitalWrite(BUZZER_PIN, (enBuzzer && (long)(buzzUntilMs - now) > 0) ? HIGH : LOW);

    hasPeople = (runMode == FORCE_PEOPLE) ? 1
              : (runMode == FORCE_NOPEOPLE) ? 0
              : (pirSeen && (now - lastMotionMs < 10000));
    outLight = hasPeople && enLight && (lightVal > 400);
    outHeat  = hasPeople && enDHT && dhtOk && (temp < 20.0f);
    outCool  = hasPeople && enDHT && dhtOk && (temp > 28.0f);
    outHum   = hasPeople && enDHT && dhtOk && (hum > 60.0f);
    digitalWrite(LED_LAMP, outLight ? HIGH : LOW);
    digitalWrite(LED_HEAT, outHeat ? HIGH : LOW);
    digitalWrite(LED_COOL, outCool ? HIGH : LOW);
    digitalWrite(LED_ALM,  outHum ? HIGH : LOW);
}

/* ================= 主程序 ================= */
void setup(void)
{
    pinMode(KEY1_PIN, INPUT_PULLUP);
    pinMode(KEY2_PIN, INPUT_PULLUP);
    pinMode(PIR_PIN, INPUT);
    pinMode(LED_LAMP, OUTPUT);
    pinMode(LED_HEAT, OUTPUT);
    pinMode(LED_COOL, OUTPUT);
    pinMode(LED_ALM, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);
    PORTC &= (uint8_t)~(I2C_SDA_MASK | I2C_SCL_MASK);  /* 开漏前提：PORT 恒 0 */
    DDRC &= (uint8_t)~(I2C_SDA_MASK | I2C_SCL_MASK);   /* 双线释放 */
    delay(100);                                        /* 等 OLED 供电稳定（原版同款） */
    dht.begin();
    oled_init();
    lists_init();
    ui_value_popup_init(&paramPop, "Mode", param_value_text, param_adjust);
    ui_check_popup_init(&chkPop, "Sensors", 4, chk_text, chk_toggle);
    ui_set_idle_frame_ticks((uint8_t)(frameMs / 20));
    ui_init(&boot_page);
    apply_standby();
}

void loop(void)
{
    static unsigned long lastTick = 0, lastSample = 0;
    unsigned long now = millis();
    if (now - lastTick >= 20) {              /* 20ms 节拍：只推进状态 */
        lastTick = now;
        ui_tick();
    }
    if (!ui_animating() && now - lastSample >= 1000) {
        lastSample = now;                    /* 动画期间暂停采样（原版结论） */
        sample_and_control();
    }
    ui_render();
}

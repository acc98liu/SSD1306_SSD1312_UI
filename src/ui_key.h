/*
 * ui_key.h —— 按键扫描：单击 / 长按事件（纯 C，读键走 ui_port）
 *
 * 事件语义与两代工程实测版一致：
 *   - 单击 CLICK：松手时触发（按下不足长按阈值）
 *   - 长按 LONG：按满 UI_KEY_LONG_MS（默认 200 ms）在按住期间立即触发，
 *     锁存——之后松手不再补报 CLICK
 * 用法：ui_tick()（20 ms 节拍）里调一次 ui_key_scan()；应用在
 * ui_dispatch() 里用 ui_key_take() 取事件（取走即清，不会重复处理）。
 */
#ifndef UI_KEY_H
#define UI_KEY_H

#include <stdint.h>
#include "ui_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_KEY_NONE  = 0,
    UI_KEY_CLICK = 1,
    UI_KEY_LONG  = 2
} ui_key_event_t;

void           ui_key_init(void);
void           ui_key_scan(void);                    /* 每节拍调用一次 */
ui_key_event_t ui_key_take(uint8_t idx);             /* 取走待处理事件（无则 NONE） */
ui_key_event_t ui_key_peek(uint8_t idx);             /* 只看不清 */
uint8_t        ui_key_down(uint8_t idx);             /* 当前是否按住 */

#ifdef __cplusplus
}
#endif

#endif /* UI_KEY_H */

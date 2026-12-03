/*
 * oled_font.h —— 字体描述与内置 ASCII 字库
 *
 * 字体以描述符接入：宽 w、高 h（像素）、页打包字模数据（列优先，
 * 每列 h/8 字节，低位在上，与 SSD1306 显存格式一致）。
 * 字模数据来源：江协科技 OLED 驱动 V2.0 的 ASCII 字表（见仓库致谢）。
 * 汉字等其它字体由应用按同样描述符外挂，不进库核心。
 */
#ifndef OLED_FONT_H
#define OLED_FONT_H

#include <stdint.h>
#include "ui_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t        w;       /* 字符宽（像素） */
    uint8_t        h;       /* 字符高（像素），须为 8 的倍数 */
    const uint8_t *data;    /* 95 个可打印 ASCII（' '~'~'）字模连续存放 */
} oled_font_t;

extern const oled_font_t oled_font_6x8;
extern const oled_font_t oled_font_8x16;

/* 读字模/位图一个字节：默认普通解引用；平台常量表在独立地址空间时，
 * 由平台侧在包含库头文件前定义 OLED_MEM_READ 覆盖（见 ui_config.h）。 */
#ifndef OLED_MEM_READ
#  define OLED_MEM_READ(p)   (*(p))
#endif
#define OLED_FONT_READ(p)    OLED_MEM_READ(p)

#ifdef __cplusplus
}
#endif

#endif /* OLED_FONT_H */

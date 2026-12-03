#ifndef CUBE_ANIM_LIB_H
#define CUBE_ANIM_LIB_H
#include <stdint.h>
/* 开机方体姿态约定与原版一致：起始 -45°、结束 +150°（均为顶角超前，总转角 195°） */
#define BOOT_A0 (-45.0f)
#define BOOT_A1 (150.0f)
void DrawCubeEx(float angleDeg, int16_t cy, int16_t scale);
void DrawMastercard3D(float angleDeg, int16_t cy);
void DrawBootCredit(int16_t hw);
#endif

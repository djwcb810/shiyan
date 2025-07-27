#ifndef __COMPLEXEFFECTS_H
#define __COMPLEXEFFECTS_H

#include "LightEffects.h" // 复合灯效需要基础灯效的支持

// ================== 复合灯效函数声明 ==================
void ComplexEffect_GlobalFade_Cycle(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic);
void ComplexEffect_SequentialFade_Cycle(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic);

#endif // __COMPLEXEFFECTS_H 
#ifndef __WS2812B_H
#define __WS2812B_H

#include "stm32f10x.h"

#define WS2812B_LED_QUANTITY 12

void WS2812B_Init(void);
void WS2812B_ClearBuf(void);
void WS2812B_SetBuf(uint32_t Color);
void WS2812B_UpdateBuf(void);

extern uint32_t WS2812B_Buf[WS2812B_LED_QUANTITY];

#endif

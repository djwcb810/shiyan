#ifndef __RED_NEC_H
#define __RED_NEC_H

#include "stm32f1xx_hal.h"

/* 宏定义 */
#define RX_DBG_EN   0

#if RX_DBG_EN
#define RX_DBG(format, ...) printf(format, ##__VA_ARGS__)
#else
#define RX_DBG(format, ...) ;
#endif

/* 函数声明 */
void hx1838_cap_start(void);
void HX1838_demo(void);
uint8_t hx1838_data_decode(void);
void hx1838_proc(uint8_t res);

#endif 
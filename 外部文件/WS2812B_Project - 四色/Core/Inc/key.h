#ifndef __KEY_H
#define __KEY_H

#include "stm32f1xx_hal.h"

// 按键GPIO定义
#define KEY1_GPIO_PORT   GPIOA
#define KEY1_GPIO_PIN    GPIO_PIN_7

#define KEY2_GPIO_PORT   GPIOA
#define KEY2_GPIO_PIN    GPIO_PIN_6

#define KEY3_GPIO_PORT   GPIOA
#define KEY3_GPIO_PIN    GPIO_PIN_5

#define KEY4_GPIO_PORT   GPIOB
#define KEY4_GPIO_PIN    GPIO_PIN_0

// 按键编号定义
#define KEY_NONE     0
#define KEY1_NUM     1
#define KEY2_NUM     2
#define KEY3_NUM     3
#define KEY4_NUM     4

// 函数声明
void Key_Init(void);
uint8_t Key_GetKeyNumber(void);
void Key_Loop(void);

#endif 
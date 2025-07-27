#ifndef __KEY_H
#define __KEY_H

#define KEY1_GPIO_PORT   GPIOA
#define KEY1_GPIO_PIN    GPIO_Pin_7

#define KEY2_GPIO_PORT   GPIOA
#define KEY2_GPIO_PIN    GPIO_Pin_6

#define KEY3_GPIO_PORT   GPIOA
#define KEY3_GPIO_PIN    GPIO_Pin_5

#define KEY4_GPIO_PORT   GPIOB
#define KEY4_GPIO_PIN    GPIO_Pin_0

void Key_Init(void);
uint8_t Key_GetKeyNumber(void);
void Key_Loop(void);

#endif

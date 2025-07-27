#include "stm32f10x.h"
#include "IO.h"

uint8_t Key_KeyNumber;

void Key_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7 | GPIO_Pin_6 | GPIO_Pin_5;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

uint8_t Key_GetKeyNumber(void)
{
    uint8_t Temp;
    Temp = Key_KeyNumber;
    Key_KeyNumber = 0;
    return Temp;
}

void Key_Loop(void)
{
    static uint8_t KeyLast[4], KeyNow[4], debounce_count[4] = {0};
    static const uint8_t DEBOUNCE_THRESHOLD = 5; // 约60ms去抖（3*20ms，主循环周期20ms）

    // 保存上一次状态
    for (uint8_t i = 0; i < 4; i++) {
        KeyLast[i] = KeyNow[i];
        KeyNow[i] = 0;
    }

    // 检测当前按键状态
    if (IO_InGet(GPIOA, GPIO_Pin_7) == 0) KeyNow[0] = 1;
    if (IO_InGet(GPIOA, GPIO_Pin_6) == 0) KeyNow[1] = 2;
    if (IO_InGet(GPIOA, GPIO_Pin_5) == 0) KeyNow[2] = 3;
    if (IO_InGet(GPIOB, GPIO_Pin_0) == 0) KeyNow[3] = 4; // Key4 on PB0

    // 去抖处理
    for (uint8_t i = 0; i < 4; i++) {
        if (KeyNow[i] == KeyLast[i]) { // 状态稳定
            if (KeyNow[i] != 0) { // 按键按下
                debounce_count[i]++;
                if (debounce_count[i] == DEBOUNCE_THRESHOLD) { // 稳定按下60ms后触发
                    Key_KeyNumber = i + 1; // 设置按键编号
                }
                if (debounce_count[i] >= DEBOUNCE_THRESHOLD) {
                    debounce_count[i] = DEBOUNCE_THRESHOLD; // 防止溢出
                }
            } else { // 按键释放
                debounce_count[i] = 0; // 重置计数器
            }
        } else { // 状态变化，重置计数器
            debounce_count[i] = 0;
        }
    }
}
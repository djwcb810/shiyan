#include "key.h"

// 全局变量
static uint8_t Key_KeyNumber = 0;  // 按键编号

/**
 * @brief 按键初始化
 * @param 无
 * @retval 无
 * @note GPIO已在gpio.c中配置，这里只需要初始化变量
 */
void Key_Init(void)
{
    Key_KeyNumber = 0;
}

/**
 * @brief 获取按键编号
 * @param 无
 * @retval 按键编号：0=无按键，1=KEY1，2=KEY2，3=KEY3，4=KEY4
 */
uint8_t Key_GetKeyNumber(void)
{
    uint8_t Temp;
    Temp = Key_KeyNumber;
    Key_KeyNumber = 0;  // 清除按键编号，避免重复触发
    return Temp;
}

/**
 * @brief 按键扫描循环
 * @param 无
 * @retval 无
 * @note 需要在主循环中定期调用，建议20ms调用一次
 */
void Key_Loop(void)
{
    static uint8_t KeyLast[4] = {0}, KeyNow[4] = {0};
    static uint8_t debounce_count[4] = {0};
    static const uint8_t DEBOUNCE_THRESHOLD = 5; // 约60ms去抖（3*20ms，主循环周期20ms）

    // 检测当前按键状态
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_7) == GPIO_PIN_RESET) KeyNow[0] = 1;
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_6) == GPIO_PIN_RESET) KeyNow[1] = 2;
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5) == GPIO_PIN_RESET) KeyNow[2] = 3;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET) KeyNow[3] = 4;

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
        KeyLast[i] = KeyNow[i]; // 保存当前状态为上次状态
    }
} 
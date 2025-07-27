#include "key.h"
#include "usart.h" // 添加串口调试支持

// 按键状态枚举
typedef enum {
    KEY_STATE_IDLE,             // 0: 空闲状态，等待有效电平
    KEY_STATE_DEBOUNCE,         // 1: 消抖状态，确认有效电平
    KEY_STATE_WAIT_RELEASE      // 2: 等待电平恢复
} KeyState_t;

// 定义按键的有效触发电平
typedef enum {
    ACTIVE_LOW,  // 低电平有效 (如此前的机械按键)
    ACTIVE_HIGH  // 高电平有效 (如新的触摸开关)
} KeyActiveLevel_t;

// 全局变量
static uint8_t g_key_number = 0;          // 当前触发的按键编号
static KeyState_t g_key_state[4] = {KEY_STATE_IDLE}; // 每个按键的状态机
static uint8_t g_debounce_count[4] = {0}; // 每个按键的消抖计数器

// 定义每个按键的硬件信息和逻辑类型
static GPIO_TypeDef* const KEY_PORTS[] = {KEY1_GPIO_PORT, KEY2_GPIO_PORT, KEY3_GPIO_PORT, KEY4_GPIO_PORT};
static const uint16_t KEY_PINS[] = {KEY1_GPIO_PIN, KEY2_GPIO_PIN, KEY3_GPIO_PIN, KEY4_GPIO_PIN};
static const uint8_t KEY_NUMS[] = {KEY1_NUM, KEY2_NUM, KEY3_NUM, KEY4_NUM};
// --- 核心改动：为每个按键定义其有效电平 ---
static const KeyActiveLevel_t KEY_ACTIVE_LEVELS[] = {
    ACTIVE_HIGH, // KEY1 (PA7) 用于触摸开关，高电平有效
    ACTIVE_LOW,  // KEY2 (PA6) 默认为低电平有效
    ACTIVE_LOW,  // KEY3 (PA5) 默认为低电平有效
    ACTIVE_LOW   // KEY4 (PB0) 机械按键，低电平有效
};
static const uint8_t KEY_COUNT = sizeof(KEY_NUMS) / sizeof(KEY_NUMS[0]);

/**
 * @brief 按键初始化
 */
void Key_Init(void)
{
    g_key_number = 0;
    for(int i = 0; i < KEY_COUNT; i++) {
        g_key_state[i] = KEY_STATE_IDLE;
        g_debounce_count[i] = 0;
    }
    
    printf("=== 混合模式按键驱动初始化完成 ===\r\n");
    printf("KEY1(PA7): 触摸开关，高电平有效，下拉输入\r\n");
    printf("KEY2(PA6): 机械按键，低电平有效，上拉输入\r\n");
    printf("KEY3(PA5): 机械按键，低电平有效，上拉输入\r\n");
    printf("KEY4(PB0): 机械按键，低电平有效，上拉输入\r\n");
    printf("按键扫描周期: 20ms, 消抖时间: 60ms\r\n");
}

/**
 * @brief 获取按键编号 (一次性)
 * @retval 按键编号：0=无, 1=KEY1, 2=KEY2, 3=KEY3, 4=KEY4
 */
uint8_t Key_GetKeyNumber(void)
{
    uint8_t key_temp = g_key_number;
    g_key_number = 0; // 读取后立即清除，防止重复触发
    return key_temp;
}

/**
 * @brief 按键扫描核心函数，建议20ms调用一次
 */
void Key_Loop(void)
{
    const uint8_t DEBOUNCE_TICKS = 2; // 消抖次数 (3 * 20ms = 60ms)
    static uint32_t debug_counter = 0;
    
    debug_counter++;
    if (debug_counter >= 50) { // 每1秒输出一次调试信息 (50 * 20ms = 1000ms)
        debug_counter = 0;
        printf("=== 按键调试信息 ===\r\n");
    }

    for (int i = 0; i < KEY_COUNT; i++)
    {
        // 1. 判断当前按键是否被"按下"或"触摸"
        uint8_t is_pressed = 0;
        GPIO_PinState pin_state = HAL_GPIO_ReadPin(KEY_PORTS[i], KEY_PINS[i]);
        
        if (KEY_ACTIVE_LEVELS[i] == ACTIVE_HIGH) {
            // 对于高电平有效的按键 (触摸开关)
            if (pin_state == GPIO_PIN_SET) {
                is_pressed = 1;
            }
        } else {
            // 对于低电平有效的按键 (机械按键)
            if (pin_state == GPIO_PIN_RESET) {
                is_pressed = 1;
            }
        }

        // 调试输出：每秒输出一次所有按键的状态
        if (debug_counter == 0) {
            printf("KEY%d: 原始电平=%s, 有效电平=%s, 状态=%d, 消抖计数=%d\r\n", 
                   i+1, 
                   (pin_state == GPIO_PIN_SET) ? "高" : "低",
                   (KEY_ACTIVE_LEVELS[i] == ACTIVE_HIGH) ? "高有效" : "低有效",
                   g_key_state[i],
                   g_debounce_count[i]);
        }

        // 2. 将"按下"或"没按下"的抽象结果送入状态机，状态机逻辑保持不变
        switch (g_key_state[i])
        {
            case KEY_STATE_IDLE:
                if (is_pressed) {
                    g_key_state[i] = KEY_STATE_DEBOUNCE;
                    g_debounce_count[i] = 0;
                    printf("KEY%d: 进入消抖状态\r\n", i+1);
                }
                break;

            case KEY_STATE_DEBOUNCE:
                if (is_pressed) {
                    g_debounce_count[i]++;
                    if (g_debounce_count[i] >= DEBOUNCE_TICKS) {
                        g_key_state[i] = KEY_STATE_WAIT_RELEASE;
                        printf("KEY%d: 消抖完成，等待释放\r\n", i+1);
                    }
                } else {
                    g_key_state[i] = KEY_STATE_IDLE;
                    printf("KEY%d: 消抖中断，返回空闲\r\n", i+1);
                }
                break;

            case KEY_STATE_WAIT_RELEASE:
                if (!is_pressed) {
                    g_key_number = KEY_NUMS[i]; // 在"松开"或"离开"时触发
                    g_key_state[i] = KEY_STATE_IDLE;
                    printf("KEY%d: 触发事件！按键编号=%d\r\n", i+1, g_key_number);
                }
                break;
        }
    }
} 
#ifndef __WS2812B_H
#define __WS2812B_H

#include "main.h"

/***************** 用户配置 *****************/

// 定义LED灯珠的数量（兼容旧接口，使用0号灯带的数量）
#define WS2812B_NUMBER_OF_LEDS WS2812B_STRIP_0_LEDS

// 多灯带配置
#define WS2812B_STRIP_COUNT 2  // 灯带数量，可以根据需要调整
#define WS2812B_STRIP_0_LEDS 50  // 第1条灯带的LED数量
#define WS2812B_STRIP_1_LEDS 0  // 第2条灯带的LED数量

/***************** 内部宏定义 *****************/

// 复位脉冲宽度 (单位: PWM周期数)
// 根据STM32的PWM频率和WS2812B时序要求计算得出
// 例如，如果PWM频率为800kHz，一个周期是1.25us。
// RESET时序要求 > 50us，所以需要的周期数 > 50 / 1.25 = 40。
// 这里设置为48，提供足够的余量。
#define WS2812B_RESET_PULSE_LEN 48

// 定义PWM数据缓冲区的总长度（兼容旧接口，使用0号灯带的缓冲区长度）
#define WS2812B_DATA_BUFFER_LEN WS2812B_STRIP_DATA_BUFFER_LEN

// 多灯带PWM缓冲区长度（取最大灯带的长度）
#define WS2812B_MAX_STRIP_LEDS 50  // 最大灯带LED数量，修复为50
#define WS2812B_STRIP_DATA_BUFFER_LEN (WS2812B_MAX_STRIP_LEDS * 24 + WS2812B_RESET_PULSE_LEN)

/***************** 多灯带结构体定义 *****************/

// 灯带缓冲区项结构体
typedef struct {
    uint32_t* color_buffer;        // 颜色缓冲区指针
    uint16_t* pwm_buffer;          // PWM缓冲区指针
    uint16_t led_count;            // 该灯带的LED数量
    uint16_t buffer_size;          // PWM缓冲区大小
    uint8_t is_active;             // 灯带是否激活
    uint8_t strip_id;              // 灯带ID
    DMA_HandleTypeDef* hdma;       // 对应DMA句柄
    TIM_HandleTypeDef* htim;       // 对应定时器句柄
    uint32_t tim_channel;          // 定时器通道号
    uint8_t channel;               // 物理通道/引脚编号
    uint32_t frameBufferCounter;   // 当前DMA传输进度
    uint8_t transfer_complete;     // DMA传输完成标志
    uint8_t transfer_in_progress;  // DMA传输进行中标志
} WS2812B_Strip_t;

// 多灯带控制结构体
typedef struct {
    WS2812B_Strip_t strips[WS2812B_STRIP_COUNT];  // 灯带数组
    uint8_t current_strip;         // 当前传输的灯带
    uint8_t transfer_complete;     // 传输完成标志
    uint8_t transfer_in_progress;  // 传输进行中标志
} WS2812B_Multi_t;

/***************** 函数声明 *****************/

/**
 * 功能：初始化WS2812B驱动（CubeMX项目中通常为空）
 */
void WS2812B_Init(void);

/**
 * 功能：所有LED熄灭（全黑）
 */
void WS2812B_Clear(void);

/**
 * 功能：设置单个LED颜色（RGB顺序，兼容旧接口）
 * 参数：
 *   LedId —— 灯珠索引（0开始）
 *   red/green/blue —— 各通道分量（0-255）
 */
void WS2812B_SetPixelColor(uint16_t LedId, uint8_t red, uint8_t green, uint8_t blue);

/**
 * 功能：将颜色缓冲区数据发送到WS2812B灯带，更新显示（兼容旧接口）
 */
void WS2812B_Update(void);

/***************** 多灯带新接口函数声明 *****************/

/**
 * 功能：初始化多灯带系统
 */
void WS2812B_Multi_Init(void);

/**
 * 功能：设置指定灯带指定LED的颜色
 * 参数：
 *   strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 *   led_id —— LED在灯带中的索引（0开始）
 *   red/green/blue —— 各通道分量（0-255）
 */
void WS2812B_SetStripPixelColor(uint8_t strip_id, uint16_t led_id, uint8_t red, uint8_t green, uint8_t blue);

/**
 * 功能：清除指定灯带的所有LED
 * 参数：strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 */
void WS2812B_ClearStrip(uint8_t strip_id);

/**
 * 功能：更新指定灯带的显示
 * 参数：strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 */
void WS2812B_UpdateStrip(uint8_t strip_id);

/**
 * 功能：更新所有灯带的显示
 */
void WS2812B_UpdateAllStrips(void);

/**
 * 功能：获取灯带传输状态
 * 返回：1=传输完成，0=传输进行中
 */
uint8_t WS2812B_GetTransferStatus(void);

/***************** 全局变量声明 *****************/

extern WS2812B_Multi_t ws2812b_multi;

#endif /* __WS2812B_H */

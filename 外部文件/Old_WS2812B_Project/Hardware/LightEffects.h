#ifndef __LIGHTEFFECTS_H
#define __LIGHTEFFECTS_H

#include <stdint.h>
#include "WS2812B.h"

// 颜色预定义（GRB格式）
#define LE_COLOR_RED     0x00FF00    // RGB(255,0,0)
#define LE_COLOR_GREEN   0xFF0000    // RGB(0,255,0)
#define LE_COLOR_BLUE    0x0000FF    // RGB(0,0,255)
#define LE_COLOR_YELLOW  0xFFFF00    // RGB(255,255,0)
#define LE_COLOR_PURPLE  0x00FFFF    // RGB(255,0,255)
#define LE_COLOR_ORANGE  0x7DFF00    // RGB(255,125,0)
#define LE_COLOR_WHITE   0xFFFFFF    // RGB(255,255,255)

// 方向定义
typedef enum {
    LE_DIR_LEFT_TO_RIGHT = 0,    // 从左到右
    LE_DIR_RIGHT_TO_LEFT,        // 从右到左
    LE_DIR_INSIDE_TO_OUTSIDE,    // 从内到外
    LE_DIR_OUTSIDE_TO_INSIDE     // 从外到内
} LightEffect_Direction;

// 效果类型定义
typedef enum {
    LE_TYPE_NORMAL = 0,          // 普通渐变效果
    LE_TYPE_SEQUENTIAL           // 逐个渐变效果
} LightEffect_Type;

// 颜色参数结构体
typedef struct {
    uint8_t r;  // 红色分量
    uint8_t g;  // 绿色分量
    uint8_t b;  // 蓝色分量
} ColorParam_t;

// 灯效状态结构体
typedef struct {
    uint8_t is_running;    // 灯效是否在运行
    uint16_t step_count;   // 当前步骤计数
    uint16_t total_steps;  // 总步骤数
    ColorParam_t current_color;  // 当前颜色
    ColorParam_t target_color;   // 目标颜色
    
    // 运行状态
    uint8_t current_led;       // 当前LED
    uint16_t progress_ms;      // 当前进度（毫秒）
    uint16_t fade_time_ms;     // 渐变时间
    uint16_t wait_time_ms;     // 等待时间
    uint8_t effect_stage;      // 当前阶段：0-渐入，1-等待，2-渐灭
    LightEffect_Direction direction; // 灯效方向
    LightEffect_Type effect_type;   // 效果类型
} LightEffect_State;

// === 主灯效全局变量声明（供main.c复用） ===
extern LightEffect_State fade_in_state;
extern LightEffect_State fade_out_state;
extern uint8_t current_step;

// === 主灯效扩展变量声明 ===
extern uint8_t main_cycle_count;           // 循环计数器
extern uint32_t main_constant_timer_ms;    // 常亮阶段计时器
extern LightEffect_State main_constant_fade_state; // 渐亮到常亮的状态机

/***** 基础灯效函数 *****/
// 控制所有LED
void LightEffect_AllOn(uint32_t Color);
void LightEffect_AllOff(void);
// 控制单个LED
void LightEffect_SetLED(uint8_t index, uint32_t Color);

/***** 基础渐变效果 *****/
// 单个LED渐入效果
void LightEffect_FadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time);
// 单个LED渐出效果                     
void LightEffect_FadeOut(LightEffect_State *state, uint16_t fade_time);
// 等待函数
uint8_t LightEffect_Wait(LightEffect_State *state, uint16_t wait_time);

// 新增：逐个LED渐入效果
void LightEffect_SequentialFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time, LightEffect_Direction direction);
// 新增：逐个LED渐出效果
void LightEffect_SequentialFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time, LightEffect_Direction direction);

/***** 灯效控制函数 *****/
// 初始化灯效
void LightEffect_Init(LightEffect_State *state,
                     uint8_t r, uint8_t g, uint8_t b,
                     uint16_t fade_time_ms,
                     uint16_t wait_time_ms,
                     LightEffect_Direction direction,
                     LightEffect_Type effect_type);  // 新增效果类型参数

// 更新灯效状态
void LightEffect_Update(LightEffect_State *state);

/***** 辅助函数 *****/
// RGB转GRB格式（WS2812B要求）
uint32_t RGBtoGRB(uint8_t r, uint8_t g, uint8_t b);

// 辅助函数
void LightEffect_SetColor(ColorParam_t *color, uint8_t r, uint8_t g, uint8_t b);

// 获取下一个LED索引
uint8_t LightEffect_GetNextLED(uint8_t current_led, LightEffect_Direction direction);

/***** 灯效管理函数 *****/
// 初始化灯效系统
void LightEffect_System_Init(void);
// 执行灯效更新
void LightEffect_Execute(void);
// 更新目标颜色
void LightEffect_UpdateTargetColor(uint8_t color_mode);
// 获取当前颜色模式
uint8_t LightEffect_GetColorMode(void);

// 所有LED同时渐亮效果
void LightEffect_GlobalFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time);

// 所有LED同时渐灭效果
void LightEffect_GlobalFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time);

/**
 * @brief 颜色渐变推进函数（线性插值）
 * @param state        状态机指针，内部保存推进状态
 * @param start_color  起始颜色
 * @param end_color    目标颜色
 * @param fade_time_ms 渐变总时长（ms）
 * @note 需每20ms调用一次，is_running=0时表示渐变完成
 */
void LightEffect_ColorTransition(LightEffect_State *state, ColorParam_t *start_color, ColorParam_t *end_color, uint16_t fade_time_ms);

#endif 
#ifndef __LIGHTEFFECTS_H
#define __LIGHTEFFECTS_H

#include <stdint.h>
#include "WS2812B.h"


// ================== 全局通用状态宏定义 ==================
// 用于所有灯效函数的返回值，表示动画是否完成
#define EFFECT_RUNNING 0    // 动画未完成
#define EFFECT_COMPLETE 1   // 动画完成

// ================== 系统节拍宏定义 ==================
#define SYSTEM_TICK_MS 20   // 系统主节拍（ms），用于动画推进、定时等

// ================== 颜色宏定义（GRB格式） ==================
#define LE_COLOR_RED     0x00FF00
#define LE_COLOR_GREEN   0xFF0000
#define LE_COLOR_BLUE    0x0000FF
#define LE_COLOR_YELLOW  0xFFFF00
#define LE_COLOR_PURPLE  0x00FFFF
#define LE_COLOR_ORANGE  0x7DFF00
#define LE_COLOR_WHITE   0xFFFFFF
#define LE_COLOR_BLACK   0x000000

// ================== 灯效方向枚举 ==================
typedef enum {
    LE_DIR_LEFT_TO_RIGHT = 0,
    LE_DIR_RIGHT_TO_LEFT,
    LE_DIR_INSIDE_TO_OUTSIDE,
    LE_DIR_OUTSIDE_TO_INSIDE
} LightEffect_Direction;

// ================== 灯效类型枚举 ==================
typedef enum {
    LE_TYPE_NORMAL = 0,
    LE_TYPE_SEQUENTIAL
} LightEffect_Type;

// ================== 颜色结构体 ==================
typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} ColorParam_t;

// ================== 灯效状态结构体 ==================
typedef struct {
    uint8_t is_running;
    uint16_t step_count;
    uint16_t total_steps;
    ColorParam_t current_color;
    ColorParam_t target_color;
    uint8_t current_led;
    uint16_t progress_ms;
    uint16_t fade_time_ms;
    uint16_t wait_time_ms;
    uint8_t effect_stage;
    LightEffect_Direction direction;
    LightEffect_Type effect_type;
} LightEffect_State;

// 动画参数结构体（精简版，仅保留必要参数）
typedef struct {
    uint16_t fade_time;      // 渐变时间（ms）
    uint8_t direction;       // 方向（如0=正向，1=反向）
} StripEffectParam_t;

// ================== strip级动画参数结构体定义 ==================

/**
 * 逐点渐亮/渐灭动画参数结构体
 * 用于LightEffect_SequentialFadeIn_Strip、LightEffect_SequentialFadeOut_Strip
 */
typedef struct {
    LightEffect_State state;         // 动画状态（进度、当前LED、是否运行等）
    ColorParam_t target_color_in;    // 目标颜色（渐亮用）
    ColorParam_t start_color_in;     // 起始颜色（渐灭用）
    uint16_t fade_time;              // 渐变时间（ms）
    LightEffect_Direction direction; // 渐变方向
} LightEffect_SequentialFade_Param_t;

/**
 * strip全体渐亮/渐灭动画参数结构体
 * 用于LightEffect_GlobalFadeIn_Strip、LightEffect_GlobalFadeOut_Strip
 */
typedef struct {
    LightEffect_State state;         // 动画状态（进度、是否运行等）
    ColorParam_t target_color;       // 目标颜色（渐亮用）
    ColorParam_t start_color;        // 起始颜色（渐灭用）
    uint16_t fade_time;              // 渐变时间（ms）
} LightEffect_GlobalFade_Param_t;

/**
 * strip颜色渐变插值动画参数结构体
 * 用于LightEffect_ColorTransition_Strip
 */
typedef struct {
    LightEffect_State state;         // 动画状态
    ColorParam_t start_color;        // 起始颜色
    ColorParam_t end_color;          // 目标颜色
    uint16_t fade_time_ms;           // 渐变时间（ms）
} LightEffect_ColorTransition_Param_t;

// ================== 全局变量声明 ==================
extern LightEffect_State fade_in_state;
extern LightEffect_State fade_out_state;
extern uint8_t current_step;
extern ColorParam_t target_color;

// ================== 基础灯效函数声明 ==================

/**
 * 功能：执行主灯效流程（可在主循环中调用）
 */
void LightEffect_Execute(void);

/**
 * 功能：所有LED全亮
 * 参数：Color —— 24位颜色值（GRB格式）
 */
void LightEffect_AllOn(uint32_t Color);
void LightEffect_AllOn_Strip(uint8_t strip_id, uint32_t Color); // 新增声明

/**
 * 功能：所有LED全灭
 */
void LightEffect_AllOff(void);

/**
 * 功能：设置指定LED像素颜色
 * 参数：
 *   index —— 像素编号
 *   Color —— 24位颜色值（GRB格式）
 */
void LightEffect_SetLED(uint8_t index, uint32_t Color);

/**
 * 功能：设置颜色结构体的RGB值
 * 参数：
 *   color —— 颜色结构体指针
 *   r/g/b —— 各通道值
 */
void LightEffect_SetColor(ColorParam_t *color, uint8_t r, uint8_t g, uint8_t b);

/**
 * 功能：RGB转GRB格式
 * 参数：r/g/b —— 各通道值
 * 返回：GRB格式24位颜色
 */
#define RGBtoGRB(r, g, b) (((uint32_t)(g) << 16) | ((uint32_t)(r) << 8) | (b))

/**
 * 功能：动画等待推进
 * 参数：
 *   state —— 动画状态指针
 *   wait_time —— 等待时间（ms）
 * 返回：0-未完成，1-完成
 */
uint8_t LightEffect_Wait(LightEffect_State *state, uint16_t wait_time);

/**
 * 功能：获取下一个LED索引（按方向）
 * 参数：
 *   strip —— 灯带指针
 *   current_led —— 当前像素编号
 *   direction —— 方向
 * 返回：下一个像素编号
 */
uint8_t LightEffect_GetNextLED(WS2812B_Strip_t *strip, uint8_t current_led, LightEffect_Direction direction);

/**
 * 功能：初始化动画状态结构体
 * 参数：
 *   state —— 状态指针
 *   r/g/b —— 初始颜色
 *   fade_time_ms —— 渐变时间
 *   wait_time_ms —— 等待时间
 *   direction —— 方向
 *   effect_type —— 动画类型
 */
void LightEffect_Init(LightEffect_State *state,
                     uint8_t r, uint8_t g, uint8_t b,
                     uint16_t fade_time_ms,
                     uint16_t wait_time_ms,
                     LightEffect_Direction direction,
                     LightEffect_Type effect_type);

/**
 * 功能：切换目标颜色（按模式）
 * 参数：color_mode —— 颜色模式编号
 */
void LightEffect_UpdateTargetColor(uint8_t color_mode);

/**
 * 功能：获取当前颜色模式编号
 * 返回：颜色模式编号
 */
uint8_t LightEffect_GetColorMode(void);

/**
 * 功能：逐点渐亮动画
 * 参数：
 *   state —— 动画状态指针
 *   target_color —— 目标颜色
 *   fade_time —— 渐变时间（ms）
 *   direction —— 渐变方向
 */
void LightEffect_SequentialFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time, LightEffect_Direction direction);

/**
 * 功能：逐点渐灭动画
 * 参数：
 *   state —— 动画状态指针
 *   start_color —— 起始颜色
 *   fade_time —— 渐变时间（ms）
 *   direction —— 渐变方向
 */
void LightEffect_SequentialFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time, LightEffect_Direction direction);

/**
 * 功能：全体渐亮动画
 * 参数：
 *   state —— 动画状态指针
 *   target_color —— 目标颜色
 *   fade_time —— 渐变时间（ms）
 */
void LightEffect_GlobalFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time);

/**
 * 功能：全体渐灭动画
 * 参数：
 *   state —— 动画状态指针
 *   start_color —— 起始颜色
 *   fade_time —— 渐变时间（ms）
 */
void LightEffect_GlobalFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time);

/**
 * 功能：颜色渐变插值动画
 * 参数：
 *   state —— 动画状态指针
 *   start_color —— 起始颜色
 *   end_color —— 目标颜色
 *   fade_time_ms —— 渐变时间（ms）
 */
void LightEffect_ColorTransition(LightEffect_State *state, ColorParam_t *start_color, ColorParam_t *end_color, uint16_t fade_time_ms);

/**
 * 功能：多灯带strip动画参数/状态初始化
 * 参数：
 *   strip_id —— 灯带编号
 *   fade_in/fade_out —— 渐亮/渐灭状态指针
 *   target_color —— 目标颜色
 *   r/g/b —— 初始颜色
 *   fade_in_time/fade_out_time —— 渐亮/渐灭时间
 *   in_dir/out_dir —— 渐亮/渐灭方向
 *   type —— 动画类型
 */
void LightEffect_System_Init_Strip(uint8_t strip_id, LightEffect_State *fade_in, LightEffect_State *fade_out, ColorParam_t *target_color,
                                   uint8_t r, uint8_t g, uint8_t b,
                                   uint16_t fade_in_time, uint16_t fade_out_time,
                                   LightEffect_Direction in_dir, LightEffect_Direction out_dir, LightEffect_Type type);

/**
 * 功能：多灯带strip全体渐亮动画
 * 参数：
 *   strip_id —— 灯带编号
 *   target_color —— 目标颜色
 *   fade_time —— 渐变时间（ms）
 */
uint8_t LightEffect_GlobalFadeIn_Strip(WS2812B_Strip_t *strip, LightEffect_GlobalFade_Param_t *param);

/**
 * 功能：多灯带strip全体渐灭动画
 * 参数：
 *   strip_id —— 灯带编号
 *   start_color —— 起始颜色
 *   fade_time —— 渐变时间（ms）
 */
uint8_t LightEffect_GlobalFadeOut_Strip(WS2812B_Strip_t *strip, LightEffect_GlobalFade_Param_t *param);

/**
 * 功能：多灯带strip逐点渐亮动画
 * 参数：
 *   strip —— 灯带指针
 *   param —— 动画参数结构体指针
 */
uint8_t LightEffect_SequentialFadeIn_Strip(WS2812B_Strip_t *strip, LightEffect_SequentialFade_Param_t *param);

/**
 * 功能：多灯带strip逐点渐灭动画
 * 参数：
 *   strip —— 灯带指针
 *   param —— 动画参数结构体指针
 */
uint8_t LightEffect_SequentialFadeOut_Strip(WS2812B_Strip_t *strip, LightEffect_SequentialFade_Param_t *param);

/**
 * 功能：多灯带strip颜色渐变插值动画
 * 参数：
 *   strip —— 灯带指针
 *   param —— 动画参数结构体指针
 */
uint8_t LightEffect_ColorTransition_Strip(WS2812B_Strip_t *strip, LightEffect_ColorTransition_Param_t *param);

#endif // __LIGHTEFFECTS_H
/**********************************************************************************
 * 文件说明：LED灯效基础功能模块（多灯带独立控制适配）
 * 
 * 主要功能：
 * 1. 多灯带strip独立动画、颜色、渐变等灯效的基础实现
 * 2. 所有操作均以strip_id为入口，支持多灯带独立推进
 * 3. 结构体化、数组化，便于扩展和维护
 * 
 * 主要接口说明：
 * - LightEffect_AllOn_Strip / AllOff_Strip / SetLED_Strip：单条灯带全亮、全灭、单点控制
 * - LightEffect_SetColor、RGBtoGRB、LightEffect_UpdateTargetColor：颜色与模式
 * - LightEffect_SequentialFadeIn_Strip / FadeOut_Strip：逐点渐亮/渐灭
 * - LightEffect_GlobalFadeIn_Strip / FadeOut_Strip：全体渐亮/渐灭
 * - LightEffect_ColorTransition_Strip：颜色渐变插值
 * - LightEffect_Marquee_Strip：跑马灯等复杂动画
 * - LightEffect_System_Init_Strip：strip级动画参数/状态初始化
 * - LightEffect_Wait、LightEffect_GetNextLED：动画推进辅助
 *
 * 适配说明：
 * - 所有动画推进、参数、状态均通过ws2812b_multi.strips[strip_id]管理
 * - 支持多灯带独立动画推进，便于扩展更多灯带和动画类型
 * - 代码结构体化、数组化，便于维护和移植
 *
 * 使用建议：
 * - 先调用LightEffect_System_Init_Strip初始化每条灯带的动画参数和状态
 * - 主循环/定时器中，分别推进每条灯带strip的动画（如调用SequentialFadeIn_Strip等）
 * - 所有动画推进、切换、显示等操作均以strip_id为入口，互不干扰
 **********************************************************************************/

#include "LightEffects.h"
#include "WS2812B.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "stm32f1xx_hal.h"
#include "main.h"
#include "tim.h"
#include "usart.h"



// ================== 全局变量定义 ==================
static uint8_t color_mode = 1; // 1-橙黄 2-深橙 3-淡黄 4-关闭

// ================== 辅助工具类函数 ==================


/**
 * 功能：设置颜色结构体的RGB值
 * 参数：
 *   color —— 颜色结构体指针
 *   r/g/b —— 各通道值
 */
void LightEffect_SetColor(ColorParam_t *color, uint8_t r, uint8_t g, uint8_t b) {
    color->r = r;
    color->g = g;
    color->b = b;
}

// ================== 基础控制类函数 ==================
/**
 * 功能：指定灯带全亮
 * 参数：
 *   strip_id —— 灯带编号
 *   Color —— 24位颜色值（GRB格式）
 */
void LightEffect_AllOn_Strip(uint8_t strip_id, uint32_t Color) {
    uint16_t led_count = ws2812b_multi.strips[strip_id].led_count;
    for(uint16_t i = 0; i < led_count; i++) {
        uint8_t r = (Color >> 16) & 0xFF;
        uint8_t g = (Color >> 8) & 0xFF;
        uint8_t b = Color & 0xFF;
        WS2812B_SetStripPixelColor(strip_id, i, r, g, b);
    }
    WS2812B_UpdateStrip(strip_id);
}

/**
 * 功能：指定灯带全灭
 * 参数：strip_id —— 灯带编号
 */
void LightEffect_AllOff_Strip(uint8_t strip_id) {
    uint16_t led_count = ws2812b_multi.strips[strip_id].led_count;
    for(uint16_t i = 0; i < led_count; i++) {
        WS2812B_SetStripPixelColor(strip_id, i, 0, 0, 0);
    }
    WS2812B_UpdateStrip(strip_id);
}

/**
 * 功能：设置指定灯带某个像素颜色
 * 参数：
 *   strip_id —— 灯带编号
 *   index —— 像素编号
 *   Color —— 24位颜色值（GRB格式）
 */
void LightEffect_SetLED_Strip(uint8_t strip_id, uint16_t index, uint32_t Color) {
    uint16_t led_count = ws2812b_multi.strips[strip_id].led_count;
    if(index < led_count) {
        uint8_t r = (Color >> 16) & 0xFF;
        uint8_t g = (Color >> 8) & 0xFF;
        uint8_t b = Color & 0xFF;
        WS2812B_SetStripPixelColor(strip_id, index, r, g, b);
        WS2812B_UpdateStrip(strip_id);
    }
}

// ================== 基础渐变类函数 ==================
/**
 * 功能：动画等待推进
 * 参数：
 *   state —— 动画状态指针
 *   wait_time —— 等待时间（ms）
 * 返回：0-未完成，1-完成
 */
uint8_t LightEffect_Wait(LightEffect_State *state, uint16_t wait_time) {
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = wait_time / 20;
        state->wait_time_ms = wait_time;
        return 0;
    }
        state->step_count++;
    if(state->step_count > state->total_steps) {
                state->is_running = 0;
        state->progress_ms = 0;
        return 1;
    }
    return 0;
}

/**
 * 功能：获取下一个LED索引（按方向）
 * 参数：
 *   current_led —— 当前像素编号
 *   direction —— 方向
 * 返回：下一个像素编号
 */
uint8_t LightEffect_GetNextLED(WS2812B_Strip_t *strip, uint8_t current_led, LightEffect_Direction direction) {
    uint8_t next_led = current_led;
    uint8_t mid_point = strip->led_count / 2;
    switch(direction) {
        case LE_DIR_LEFT_TO_RIGHT:
            next_led = current_led + 1;
            // 当计算出的下一个索引超出范围时，我们不再将它归零，
            // 而是直接返回这个超出范围的值。
            // 上层函数可以通过判断 next_led >= led_count 来得知动画已完成。
            // if(next_led >= strip->led_count) next_led = 0; // <--- 注释或删除此行
            break;
        case LE_DIR_RIGHT_TO_LEFT:
            if(current_led == 0) {
                // 当到达最左边时，返回超出范围的值表示完成
                next_led = 0xFF; // 使用一个超出范围的值
            } else {
                next_led = current_led - 1;
            }
            break;
        case LE_DIR_INSIDE_TO_OUTSIDE:
            if(current_led < mid_point) {
                next_led = mid_point + current_led + 1;
                if(next_led >= strip->led_count) {
                    // 当超出范围时，返回超出范围的值表示完成
                    next_led = 0xFF;
                }
            } else {
                next_led = strip->led_count - current_led - 2;
                if(next_led >= mid_point) {
                    // 当超出范围时，返回超出范围的值表示完成
                    next_led = 0xFF;
                }
            }
            break;
        case LE_DIR_OUTSIDE_TO_INSIDE:
            if(current_led == 0) {
                next_led = strip->led_count - 1;
            } else if(current_led == strip->led_count - 1) {
                // 当到达最右边时，返回超出范围的值表示完成
                next_led = 0xFF;
            } else if(current_led < mid_point) {
                next_led = strip->led_count - current_led - 1;
            } else {
                next_led = strip->led_count - current_led;
            }
            break;
    }
    return next_led;
}

// ================== 状态初始化 ==================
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
                     LightEffect_Type effect_type) {
    state->is_running = 0;
    state->step_count = 0;
    state->total_steps = 0;
    state->current_led = 0;
    state->progress_ms = 0;
    state->fade_time_ms = fade_time_ms;
    state->wait_time_ms = wait_time_ms;
    state->effect_stage = 0;
    state->direction = direction;
    state->effect_type = effect_type;
    state->current_color.r = r;
    state->current_color.g = g;
    state->current_color.b = b;
}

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
                                   LightEffect_Direction in_dir, LightEffect_Direction out_dir, LightEffect_Type type) {
    // 初始化目标颜色
    LightEffect_SetColor(target_color, r, g, b);
    // 初始化渐亮状态
    LightEffect_Init(fade_in, r, g, b, fade_in_time, 10, in_dir, type);
    // 初始化渐灭状态
    LightEffect_Init(fade_out, r, g, b, fade_out_time, 10, out_dir, type);
}

/**
 * 功能：多灯带strip逐点渐亮动画（V8.0重构，使用控制状态参数）
 * 参数：
 *   strip —— 指向本灯带结构体
 *   param —— 指向动画参数结构体（含状态、进度、目标颜色等）
 *   ctrl_state —— 控制状态指针
 * 返回值：
 *   EFFECT_RUNNING —— 动画未完成
 *   EFFECT_COMPLETE —— 动画已完成
 */
uint8_t LightEffect_SequentialFadeIn_Strip(WS2812B_Strip_t *strip, LightEffect_SequentialFade_Param_t *param, const Strip_Control_State_t *ctrl_state) {
    // 非阻塞顺序渐亮动画推进函数
    // 每次调用只推进当前LED的一个渐变步，所有状态封装在param->state
    // 返回EFFECT_RUNNING或EFFECT_COMPLETE

    uint16_t led_count = strip->led_count;
    // 1. 首次运行初始化
    if (!param->state.is_running) {
        // 1. 计算基础动画步数
        uint32_t base_total_steps = param->fade_time / SYSTEM_TICK_MS;
        if (base_total_steps == 0) base_total_steps = 1;

        // 2. 应用控制状态中的速度参数
        // 速度值范围1-100，值越大动画越快（步数越少）
        param->state.total_steps = base_total_steps * (101 - ctrl_state->speed) / 100;

        // 3. 确保步数至少为1
        if (param->state.total_steps < 1) param->state.total_steps = 1;

        param->state.is_running = 1;
        param->state.current_led = 0;
        param->state.step_count = 0;
        
        // 清空灯带，保证动画起点一致
        LightEffect_AllOff_Strip(strip->strip_id);
    }
    // 2. 判断是否所有LED已完成
    if (param->state.current_led >= led_count || param->state.current_led == 0xFF) {
        param->state.is_running = 0;
        return EFFECT_COMPLETE;
    }
    // 3. 计算当前LED的颜色值（线性渐变）
    uint8_t r = (param->target_color_in.r * param->state.step_count) / param->state.total_steps;
    uint8_t g = (param->target_color_in.g * param->state.step_count) / param->state.total_steps;
    uint8_t b = (param->target_color_in.b * param->state.step_count) / param->state.total_steps;
    
    // 应用控制状态中的亮度
    r = (uint32_t)r * ctrl_state->brightness / 255;
    g = (uint32_t)g * ctrl_state->brightness / 255;
    b = (uint32_t)b * ctrl_state->brightness / 255;

    // 4. 刷新当前LED
    WS2812B_SetStripPixelColor(strip->strip_id, param->state.current_led, r, g, b);
    WS2812B_UpdateStrip(strip->strip_id);
    // 5. 推进步数
    param->state.step_count++;
    // 6. 判断当前LED是否渐变完成
    if (param->state.step_count < param->state.total_steps) {
        return EFFECT_RUNNING;
    }
    // 7. 最终设为目标色（应用亮度）
    r = (uint32_t)param->target_color_in.r * ctrl_state->brightness / 255;
    g = (uint32_t)param->target_color_in.g * ctrl_state->brightness / 255;
    b = (uint32_t)param->target_color_in.b * ctrl_state->brightness / 255;
    WS2812B_SetStripPixelColor(strip->strip_id, param->state.current_led, r, g, b);
    WS2812B_UpdateStrip(strip->strip_id);
    // 8. 切换到下一个LED
    param->state.current_led = LightEffect_GetNextLED(strip, param->state.current_led, param->state.direction);
    param->state.step_count = 0;
    
    return EFFECT_RUNNING;
}

/**
 * 功能：多灯带strip逐点渐灭动画（V8.0重构，使用控制状态参数）
 * 参数：
 *   strip —— 指向本灯带结构体
 *   param —— 指向动画参数结构体（含状态、进度、起始颜色等）
 *   ctrl_state —— 控制状态指针
 * 返回值：
 *   EFFECT_RUNNING —— 动画未完成
 *   EFFECT_COMPLETE —— 动画已完成
 * 说明：
 *   - 动画速度由控制状态中的speed参数控制
 *   - 速度值范围1-100，值越大动画越快
 */
uint8_t LightEffect_SequentialFadeOut_Strip(WS2812B_Strip_t *strip, LightEffect_SequentialFade_Param_t *param, const Strip_Control_State_t *ctrl_state) {
    // 非阻塞顺序渐灭动画推进函数
    // 每次调用只推进当前LED的一个渐变步，所有状态封装在param->state
    // 返回EFFECT_RUNNING或EFFECT_COMPLETE

    uint16_t led_count = strip->led_count;
    // 1. 首次运行初始化
    if (!param->state.is_running) {
        // 1. 计算基础动画步数
        uint32_t base_total_steps = param->fade_time / SYSTEM_TICK_MS;
        if (base_total_steps == 0) base_total_steps = 1;

        // 2. 应用控制状态中的速度参数
        // 确保速度值在1-100范围内
        uint8_t speed = (ctrl_state->speed > 100) ? 100 : (ctrl_state->speed < 1) ? 1 : ctrl_state->speed;
        // 速度值越大，乘数越小，最终步数越少，动画越快
        param->state.total_steps = base_total_steps * (101 - speed) / 100;

        // 3. 确保步数至少为1
        if (param->state.total_steps < 1) param->state.total_steps = 1;

        param->state.is_running = 1;
        param->state.current_led = 0;
        param->state.step_count = 0;
    }
    
    // 2. 判断是否所有LED已完成
    if (param->state.current_led >= led_count || param->state.current_led == 0xFF) {
        param->state.is_running = 0;
        return EFFECT_COMPLETE;
    }
    
    // 3. 计算当前LED的颜色值（线性渐灭）
    uint32_t remaining_steps = param->state.total_steps - param->state.step_count;
    uint8_t r = (param->start_color_in.r * remaining_steps) / param->state.total_steps;
    uint8_t g = (param->start_color_in.g * remaining_steps) / param->state.total_steps;
    uint8_t b = (param->start_color_in.b * remaining_steps) / param->state.total_steps;
    
    // 应用控制状态中的亮度
    r = (uint32_t)r * ctrl_state->brightness / 255;
    g = (uint32_t)g * ctrl_state->brightness / 255;
    b = (uint32_t)b * ctrl_state->brightness / 255;

    // 4. 刷新当前LED
    WS2812B_SetStripPixelColor(strip->strip_id, param->state.current_led, r, g, b);
    WS2812B_UpdateStrip(strip->strip_id);
    
    // 5. 推进步数
    param->state.step_count++;
    
    // 6. 判断当前LED是否渐变完成
    if (param->state.step_count < param->state.total_steps) {
        return EFFECT_RUNNING;
    }
    
    // 7. 最终设为熄灭
    WS2812B_SetStripPixelColor(strip->strip_id, param->state.current_led, 0, 0, 0);
    WS2812B_UpdateStrip(strip->strip_id);
    
    // 8. 切换到下一个LED
    param->state.current_led = LightEffect_GetNextLED(strip, param->state.current_led, param->state.direction);
    param->state.step_count = 0;
    
    return EFFECT_RUNNING;
}

/**
 * 功能：多灯带strip全体渐亮动画（V8.0重构，使用控制状态参数）
 * 参数：
 *   strip —— 指向本灯带结构体
 *   param —— 指向动画参数结构体（含目标颜色、渐变时间等）
 *   ctrl_state —— 控制状态指针
 * 返回值：
 *   EFFECT_RUNNING —— 动画未完成
 *   EFFECT_COMPLETE —— 动画已完成
 * 说明：
 *   - 动画总时长和颜色变化速度由控制状态中的speed参数控制
 *   - 速度值范围1-100，值越大动画越快
 */
uint8_t LightEffect_GlobalFadeIn_Strip(WS2812B_Strip_t *strip, LightEffect_GlobalFade_Param_t *param, const Strip_Control_State_t *ctrl_state)
{
    // 计算动画总步数，基于控制状态中的速度参数
    // 速度越快，总步数越少，动画越快完成
    uint32_t total_steps = (param->fade_time / SYSTEM_TICK_MS) * (101 - ctrl_state->speed) / 100;
    if (total_steps < 1) total_steps = 1; // 确保至少有1步

    // 首次运行时，初始化状态
    if (!param->state.is_running) {
        param->state.is_running = 1;
        param->state.step_count = 0;
    }
    
    // 计算当前步的颜色值
    uint8_t r = (param->target_color.r * param->state.step_count) / total_steps;
    uint8_t g = (param->target_color.g * param->state.step_count) / total_steps;
    uint8_t b = (param->target_color.b * param->state.step_count) / total_steps;

    // 应用亮度控制
    r = (uint32_t)r * ctrl_state->brightness / 255;
    g = (uint32_t)g * ctrl_state->brightness / 255;
    b = (uint32_t)b * ctrl_state->brightness / 255;

    // 应用颜色到所有LED
    for (uint16_t i = 0; i < strip->led_count; i++) {
        WS2812B_SetStripPixelColor(strip->strip_id, i, r, g, b);
    }
    WS2812B_UpdateStrip(strip->strip_id);
    
    // 更新步数计数器
    param->state.step_count++;
    
    // 检查动画是否完成
    if (param->state.step_count > total_steps) {
        param->state.is_running = 0;
        return EFFECT_COMPLETE;
    }
    return EFFECT_RUNNING;
}

/**
 * 功能：多灯带strip全体渐灭动画（V8.0重构，使用控制状态参数）
 * 参数：
 *   strip —— 指向本灯带结构体
 *   param —— 指向动画参数结构体（含起始颜色、渐变时间等）
 *   ctrl_state —— 控制状态指针
 * 返回值：
 *   EFFECT_RUNNING —— 动画未完成
 *   EFFECT_COMPLETE —— 动画已完成
 * 说明：
 *   - 动画总时长和颜色变化速度由控制状态中的speed参数控制
 *   - 速度值范围1-100，值越大动画越快
 */
uint8_t LightEffect_GlobalFadeOut_Strip(WS2812B_Strip_t *strip, LightEffect_GlobalFade_Param_t *param, const Strip_Control_State_t *ctrl_state)
{
    // 计算动画总步数，基于控制状态中的速度参数
    // 速度越快，总步数越少，动画越快完成
    uint32_t total_steps = (param->fade_time / SYSTEM_TICK_MS) * (101 - ctrl_state->speed) / 100;
    if (total_steps < 1) total_steps = 1; // 确保至少有1步

    // 首次运行时，初始化状态
    if (!param->state.is_running) {
        param->state.is_running = 1;
        param->state.step_count = 0;
    }
    
    // 计算当前步的颜色值（从起始颜色渐变到黑色）
    uint8_t r = param->start_color.r * (total_steps - param->state.step_count) / total_steps;
    uint8_t g = param->start_color.g * (total_steps - param->state.step_count) / total_steps;
    uint8_t b = param->start_color.b * (total_steps - param->state.step_count) / total_steps;

    // 应用亮度控制
    r = (uint32_t)r * ctrl_state->brightness / 255;
    g = (uint32_t)g * ctrl_state->brightness / 255;
    b = (uint32_t)b * ctrl_state->brightness / 255;

    // 应用颜色到所有LED
    for (uint16_t i = 0; i < strip->led_count; i++) {
        WS2812B_SetStripPixelColor(strip->strip_id, i, r, g, b);
    }
    WS2812B_UpdateStrip(strip->strip_id);
    
    // 更新步数计数器
    param->state.step_count++;
    
    // 检查动画是否完成
    if (param->state.step_count > total_steps) {
        param->state.is_running = 0;
        return EFFECT_COMPLETE;
    }
    return EFFECT_RUNNING;
}

/**
 * 功能：多灯带strip颜色渐变插值动画（V8.0重构，使用控制状态参数）
 * 参数：
 *   strip —— 指向本灯带结构体
 *   param —— 指向动画参数结构体（含起始颜色、目标颜色、渐变时间等）
 *   ctrl_state —— 控制状态指针
 * 返回值：
 *   EFFECT_RUNNING —— 动画未完成
 *   EFFECT_COMPLETE —— 动画已完成
 * 说明：
 *   - 动画速度由控制状态中的speed参数控制
 *   - 亮度由控制状态中的brightness参数控制
 */
uint8_t LightEffect_ColorTransition_Strip(WS2812B_Strip_t *strip, LightEffect_ColorTransition_Param_t *param, const Strip_Control_State_t *ctrl_state) {
    // 非阻塞颜色插值动画推进函数
    // 每次调用只推进一帧，所有状态封装在param->state
    // 返回EFFECT_RUNNING或EFFECT_COMPLETE

    uint16_t led_count = strip->led_count;
    // 1. 首次运行初始化
    if (!param->state.is_running) {
        param->state.is_running = 1;
        param->state.step_count = 0;
        param->state.total_steps = param->fade_time_ms / SYSTEM_TICK_MS;
        if (param->state.total_steps == 0) param->state.total_steps = 1;
        param->state.current_color = param->start_color;
        param->state.target_color = param->end_color;
    }
    // 2. 线性插值计算当前颜色
    uint8_t r = param->start_color.r + (int16_t)(param->end_color.r - param->start_color.r) * param->state.step_count / param->state.total_steps;
    uint8_t g = param->start_color.g + (int16_t)(param->end_color.g - param->start_color.g) * param->state.step_count / param->state.total_steps;
    uint8_t b = param->start_color.b + (int16_t)(param->end_color.b - param->start_color.b) * param->state.step_count / param->state.total_steps;
    param->state.current_color.r = r;
    param->state.current_color.g = g;
    param->state.current_color.b = b;
    // 3. 应用控制状态中的亮度并刷新所有LED
    uint8_t brightness_r = (uint32_t)r * ctrl_state->brightness / 255;
    uint8_t brightness_g = (uint32_t)g * ctrl_state->brightness / 255;
    uint8_t brightness_b = (uint32_t)b * ctrl_state->brightness / 255;
    
    for (uint16_t i = 0; i < led_count; i++) {
        WS2812B_SetStripPixelColor(strip->strip_id, i, brightness_r, brightness_g, brightness_b);
    }
    WS2812B_UpdateStrip(strip->strip_id);
    // 4. 推进步数
    param->state.step_count++;
    // 5. 判断动画是否完成
    if (param->state.step_count > param->state.total_steps) {
        param->state.is_running = 0;
        param->state.current_color = param->end_color;
        // 最终再刷新一次，确保到位，并应用亮度控制
        uint8_t final_r = (uint32_t)param->end_color.r * ctrl_state->brightness / 255;
        uint8_t final_g = (uint32_t)param->end_color.g * ctrl_state->brightness / 255;
        uint8_t final_b = (uint32_t)param->end_color.b * ctrl_state->brightness / 255;
        
        for (uint16_t i = 0; i < led_count; i++) {
            WS2812B_SetStripPixelColor(strip->strip_id, i, final_r, final_g, final_b);
        }
        WS2812B_UpdateStrip(strip->strip_id);
        return EFFECT_COMPLETE;
    }
    return EFFECT_RUNNING;
    }

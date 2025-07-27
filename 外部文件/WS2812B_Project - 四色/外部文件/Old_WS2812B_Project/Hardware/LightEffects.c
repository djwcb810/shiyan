/**********************************************************************************
 * 文件说明：LED灯效基础功能模块
 * 
 * 本模块提供的基础功能：
 * 1. LED基础控制
 *    - LightEffect_AllOn：所有LED开启
 *    - LightEffect_AllOff：所有LED关闭
 *    - LightEffect_SetLED：设置单个LED
 * 
 * 2. 颜色控制
 *    - LightEffect_SetColor：设置RGB颜色
 *    - RGBtoGRB：颜色格式转换
 *    - LightEffect_UpdateTargetColor：更新目标颜色
 *    - LightEffect_GetColorMode：获取当前颜色模式
 * 
 * 3. 渐变效果
 *    - LightEffect_SequentialFadeIn：逐个LED渐入
 *    - LightEffect_SequentialFadeOut：逐个LED渐出
 *    - LightEffect_GlobalFadeIn：所有LED同时渐入
 *    - LightEffect_GlobalFadeOut：所有LED同时渐出
 * 
 * 4. 状态控制
 *    - LightEffect_Init：初始化灯效状态
 *    - LightEffect_System_Init：系统初始化
 *    - LightEffect_Wait：等待函数
 *    - LightEffect_GetNextLED：获取下一个LED索引
 * 
 * 参数说明：
 * - LED数量：由WS2812B.h中的WS2812B_LED_QUANTITY定义
 * - 颜色模式：
 *   · 模式1：橙黄色 (255, 178, 102)
 *   · 模式2：稍深橙黄色 (255, 128, 0)
 *   · 模式3：淡黄色 (255, 217, 178)
 *   · 模式4：关闭 (0, 0, 0)
 * 
 * 使用说明：
 * 1. 调用LightEffect_System_Init进行初始化
 * 2. 可以直接调用基础控制函数进行简单控制
 * 3. 渐变效果函数需要循环调用直到完成
 * 4. 使用LightEffect_Wait实现精确延时
 **********************************************************************************/

#include "LightEffects.h"
#include "WS2812B.h"
#include "USART.h"

/***** 全局变量 *****/
LightEffect_State fade_in_state;   // 渐亮状态
LightEffect_State fade_out_state;  // 渐灭状态
uint8_t current_step = 0;          // 当前执行步骤
ColorParam_t target_color;         // 目标颜色
static uint8_t color_mode = 1;           // 颜色模式：1-橙黄色 2-稍深橙黄色 3-淡黄色 4-关闭

// === 主灯效扩展变量定义 ===
uint8_t main_cycle_count = 0;           // 循环计数器（0-2，共3次循环）
uint32_t main_constant_timer_ms = 0;    // 常亮阶段计时器
LightEffect_State main_constant_fade_state; // 渐亮到常亮的状态机

/***** 系统管理类函数 *****/

// 获取当前颜色模式
uint8_t LightEffect_GetColorMode(void)
{
    return color_mode;
}

// 更新目标颜色
void LightEffect_UpdateTargetColor(uint8_t new_color_mode)
{
    color_mode = new_color_mode;
    switch(color_mode)
    {
        case 1: // 橙黄色
            LightEffect_SetColor(&target_color, 255, 178, 102);
            USART1_Printf("切换颜色：橙黄色\r\n");
            break;
        case 2: // 稍深橙黄色
            LightEffect_SetColor(&target_color, 255, 128, 0);
            USART1_Printf("切换颜色：稍深橙黄色\r\n");
            break;
        case 3: // 淡黄色
            LightEffect_SetColor(&target_color, 255, 217, 178);
            USART1_Printf("切换颜色：淡黄色\r\n");
            break;
        case 4: // 关闭
            LightEffect_SetColor(&target_color, 0, 0, 0);
            USART1_Printf("关闭灯光\r\n");
            break;
    }
}

/***** 辅助工具类函数 *****/

// RGB转GRB格式
uint32_t RGBtoGRB(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint32_t)g << 16 | (uint32_t)r << 8 | b;
}

// 设置颜色
void LightEffect_SetColor(ColorParam_t *color, uint8_t r, uint8_t g, uint8_t b)
{
    color->r = r;
    color->g = g;
    color->b = b;
}

// 初始化灯效状态
void LightEffect_Init(LightEffect_State *state,
                     uint8_t r, uint8_t g, uint8_t b,
                     uint16_t fade_time_ms,
                     uint16_t wait_time_ms,
                     LightEffect_Direction direction,
                     LightEffect_Type effect_type)
{
    // 初始化状态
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
    
    // 初始化颜色
    state->current_color.r = r;
    state->current_color.g = g;
    state->current_color.b = b;
}

/***** 基础控制类函数 *****/

// 所有LED开启
void LightEffect_AllOn(uint32_t Color)
{
    WS2812B_SetBuf(Color);
    WS2812B_UpdateBuf();
}

// 所有LED关闭
void LightEffect_AllOff(void)
{
    WS2812B_SetBuf(0x000000);
    WS2812B_UpdateBuf();
}

// 设置单个LED
void LightEffect_SetLED(uint8_t index, uint32_t Color)
{
    if(index < WS2812B_LED_QUANTITY) {
        WS2812B_Buf[index] = Color;
    }
}

/***** 基础渐变类函数 *****/

// 等待函数
uint8_t LightEffect_Wait(LightEffect_State *state, uint16_t wait_time)
{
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
        return 1;  // 等待完成
    }
    
    return 0;  // 等待中
}

// 获取下一个LED索引
uint8_t LightEffect_GetNextLED(uint8_t current_led, LightEffect_Direction direction)
{
    uint8_t next_led = current_led;
    uint8_t mid_point = WS2812B_LED_QUANTITY / 2;
    
    switch(direction) {
        case LE_DIR_LEFT_TO_RIGHT:
            next_led = current_led + 1;
            if(next_led >= WS2812B_LED_QUANTITY) {
                next_led = 0;  // 序列结束
            }
            break;
            
        case LE_DIR_RIGHT_TO_LEFT:
            if(current_led == 0) {
                next_led = 0;  // 序列结束
            } else {
                next_led = current_led - 1;
            }
            break;
            
        case LE_DIR_INSIDE_TO_OUTSIDE:
            if(current_led < mid_point) {
                next_led = mid_point + current_led + 1;
                if(next_led >= WS2812B_LED_QUANTITY) {
                    next_led = mid_point - (current_led + 2);
                }
            } else {
                next_led = WS2812B_LED_QUANTITY - current_led - 2;
                if(next_led >= mid_point) {
                    next_led = 0;
                }
            }
            break;
            
        case LE_DIR_OUTSIDE_TO_INSIDE:
            if(current_led == 0) {
                next_led = WS2812B_LED_QUANTITY - 1;
            } else if(current_led == WS2812B_LED_QUANTITY - 1) {
                next_led = 1;
            } else if(current_led < mid_point) {
                next_led = WS2812B_LED_QUANTITY - current_led - 1;
            } else {
                next_led = WS2812B_LED_QUANTITY - current_led;
            }
            break;
    }
    
    return next_led;
}

// 初始化灯效系统
void LightEffect_System_Init(void)
{
    // 初始化目标颜色
    LightEffect_SetColor(&target_color, 255, 178, 102);  // 默认橙黄色
    
    // 初始化渐亮状态 - 从左到右
    LightEffect_Init(&fade_in_state, 
                    255, 178, 102,  // 初始颜色
                    100,            // 渐变时间
                    10,             // 等待时间
                    LE_DIR_LEFT_TO_RIGHT,  // 从左到右
                    LE_TYPE_SEQUENTIAL);   // 逐个渐变效果
    
    // 初始化渐灭状态 - 从右到左
    LightEffect_Init(&fade_out_state, 
                    255, 178, 102,  // 初始颜色
                    100,            // 渐变时间
                    10,             // 等待时间
                    LE_DIR_RIGHT_TO_LEFT,  // 从右到左
                    LE_TYPE_SEQUENTIAL);   // 逐个渐变效果
}

/***** 高级渐变类函数 *****/

// 逐个LED渐入效果
void LightEffect_SequentialFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time, LightEffect_Direction direction)
{
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = fade_time / 20;
        state->fade_time_ms = fade_time;
        state->target_color = *target_color;
        state->direction = direction;
    }

    // 计算当前LED的颜色
    uint8_t current_r = (state->target_color.r * state->step_count) / state->total_steps;
    uint8_t current_g = (state->target_color.g * state->step_count) / state->total_steps;
    uint8_t current_b = (state->target_color.b * state->step_count) / state->total_steps;
    
    // 更新当前LED
    LightEffect_SetLED(state->current_led, RGBtoGRB(current_r, current_g, current_b));
    
    // 更新步骤
    state->step_count++;
    if(state->step_count > state->total_steps) {
        state->is_running = 0;
        state->step_count = 0;
        
        // 设置最终亮度
        LightEffect_SetLED(state->current_led, 
                          RGBtoGRB(state->target_color.r, 
                                  state->target_color.g, 
                                  state->target_color.b));
        
        // 移动到下一个LED
        state->current_led = LightEffect_GetNextLED(state->current_led, state->direction);
    }
    
    // 更新LED缓冲区
    WS2812B_UpdateBuf();
}

// 逐个LED渐灭效果
void LightEffect_SequentialFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time, LightEffect_Direction direction)
{
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = fade_time / 20;
        state->fade_time_ms = fade_time;
        state->current_color = *start_color;
        state->direction = direction;
    }
    
    // 计算当前LED的颜色
    uint8_t current_r = (state->current_color.r * (state->total_steps - state->step_count)) / state->total_steps;
    uint8_t current_g = (state->current_color.g * (state->total_steps - state->step_count)) / state->total_steps;
    uint8_t current_b = (state->current_color.b * (state->total_steps - state->step_count)) / state->total_steps;
    
    // 更新当前LED
    LightEffect_SetLED(state->current_led, RGBtoGRB(current_r, current_g, current_b));
    
    // 更新步骤
    state->step_count++;
    if(state->step_count > state->total_steps) {
        state->is_running = 0;
        state->step_count = 0;
        
        // 确保LED完全熄灭
        LightEffect_SetLED(state->current_led, 0);
        
        // 移动到下一个LED
        state->current_led = LightEffect_GetNextLED(state->current_led, state->direction);
    }
    
    // 更新LED缓冲区
    WS2812B_UpdateBuf();
}

// 所有LED同时渐亮效果
void LightEffect_GlobalFadeIn(LightEffect_State *state, ColorParam_t *target_color, uint16_t fade_time)
{
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = fade_time / 20;  // 20ms per step
        state->fade_time_ms = fade_time;
        state->target_color = *target_color;
    }

    // 计算当前亮度
    uint8_t current_r = (state->target_color.r * state->step_count) / state->total_steps;
    uint8_t current_g = (state->target_color.g * state->step_count) / state->total_steps;
    uint8_t current_b = (state->target_color.b * state->step_count) / state->total_steps;
    
    // 更新所有LED
    uint32_t color = RGBtoGRB(current_r, current_g, current_b);
    WS2812B_SetBuf(color);
    WS2812B_UpdateBuf();
    
    // 更新步骤
    state->step_count++;
    if(state->step_count > state->total_steps) {
        state->is_running = 0;
        state->step_count = 0;
        
        // 设置最终亮度
        WS2812B_SetBuf(RGBtoGRB(state->target_color.r, 
                                state->target_color.g, 
                                state->target_color.b));
        WS2812B_UpdateBuf();
    }
}

// 所有LED同时渐灭效果
void LightEffect_GlobalFadeOut(LightEffect_State *state, ColorParam_t *start_color, uint16_t fade_time)
{
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = fade_time / 20;  // 20ms per step
        state->fade_time_ms = fade_time;
        state->current_color = *start_color;
    }
    
    // 计算当前亮度
    uint8_t current_r = (state->current_color.r * (state->total_steps - state->step_count)) / state->total_steps;
    uint8_t current_g = (state->current_color.g * (state->total_steps - state->step_count)) / state->total_steps;
    uint8_t current_b = (state->current_color.b * (state->total_steps - state->step_count)) / state->total_steps;
    
    // 更新所有LED
    uint32_t color = RGBtoGRB(current_r, current_g, current_b);
    WS2812B_SetBuf(color);
    WS2812B_UpdateBuf();
    
    // 更新步骤
    state->step_count++;
    if(state->step_count > state->total_steps) {
        state->is_running = 0;
        state->step_count = 0;
        
        // 确保LED完全熄灭
        WS2812B_SetBuf(0);
        WS2812B_UpdateBuf();
    }
}

// 颜色渐变推进函数（线性插值）
void LightEffect_ColorTransition(LightEffect_State *state, ColorParam_t *start_color, ColorParam_t *end_color, uint16_t fade_time_ms)
{
    if(!state->is_running) {
        state->is_running = 1;
        state->step_count = 0;
        state->total_steps = fade_time_ms / 20;
        if(state->total_steps == 0) state->total_steps = 1;
        state->current_color = *start_color;
        state->target_color = *end_color;
    }

    // 线性插值计算当前颜色
    uint8_t r = start_color->r + (int16_t)(end_color->r - start_color->r) * state->step_count / state->total_steps;
    uint8_t g = start_color->g + (int16_t)(end_color->g - start_color->g) * state->step_count / state->total_steps;
    uint8_t b = start_color->b + (int16_t)(end_color->b - start_color->b) * state->step_count / state->total_steps;
    state->current_color.r = r;
    state->current_color.g = g;
    state->current_color.b = b;

    // 刷新所有LED
    uint32_t color = RGBtoGRB(r, g, b);
    WS2812B_SetBuf(color);
    WS2812B_UpdateBuf();

    state->step_count++;
    if(state->step_count > state->total_steps) {
        state->is_running = 0;
        state->current_color = *end_color;
        // 最终再刷新一次，确保到位
        color = RGBtoGRB(end_color->r, end_color->g, end_color->b);
        WS2812B_SetBuf(color);
        WS2812B_UpdateBuf();
    }
}

// 执行灯效更新（放在最后因为它调用了很多其他函数）
void LightEffect_Execute(void)
{
    switch(current_step)
    {
        case 0:  // 渐亮阶段
            if(!fade_in_state.is_running && fade_in_state.current_led == 0) {
                // 开始新的渐亮循环
                WS2812B_ClearBuf();
                WS2812B_UpdateBuf();
                USART1_Printf("开始渐亮循环\r\n");
            }
            
            // 执行渐亮效果 - 从左到右
            LightEffect_SequentialFadeIn(&fade_in_state, &target_color, 200, LE_DIR_LEFT_TO_RIGHT);
            
            // 检查是否完成一轮渐亮
            if(!fade_in_state.is_running && fade_in_state.current_led == 0) {
                current_step = 1;  // 进入等待阶段
                USART1_Printf("渐亮完成\r\n");
            }
            break;
            
        case 1:  // 等待阶段
            if(LightEffect_Wait(&fade_in_state, 1000)) {
                current_step = 2;
                // 准备渐灭状态 - 从最后一个LED开始
                fade_out_state.current_led = WS2812B_LED_QUANTITY - 1;
                fade_out_state.is_running = 0;
                fade_out_state.step_count = 0;
                
                // 确保所有LED都是亮着的
                for(uint8_t i = 0; i < WS2812B_LED_QUANTITY; i++) {
                    WS2812B_Buf[i] = RGBtoGRB(target_color.r, target_color.g, target_color.b);
                }
                WS2812B_UpdateBuf();
                
                USART1_Printf("开始渐灭循环\r\n");
            }
            break;
            
        case 2:  // 渐灭阶段
            // 执行渐灭效果 - 从右到左
            LightEffect_SequentialFadeOut(&fade_out_state, &target_color, 200, LE_DIR_RIGHT_TO_LEFT);
            
            // 检查是否完成一轮渐灭
            if(!fade_out_state.is_running && fade_out_state.current_led == 0) {
                current_step = 3;  // 进入等待阶段
                // 确保所有LED都是关闭的
                WS2812B_ClearBuf();
                WS2812B_UpdateBuf();
                USART1_Printf("渐灭完成\r\n");
            }
            break;
            
        case 3:  // 等待阶段
            if(LightEffect_Wait(&fade_out_state, 1000)) {
                current_step = 0;  // 重新开始循环
                // 重置两个状态
                fade_in_state.current_led = 0;
                fade_in_state.is_running = 0;
                fade_in_state.step_count = 0;
                
                // 不重置fade_out_state的current_led，让它保持在0
                fade_out_state.is_running = 0;
                fade_out_state.step_count = 0;
                
                USART1_Printf("开始新循环\r\n");
            }
            break;
            
        default:
            current_step = 0;
            break;
    }
}


#include "WS2812B.h"
#include "tim.h" // 引入TIM句柄的头文件
#include "dma.h" // 引入DMA句柄的头文件，确保hdma_tim2_ch1/hdma_tim1_ch1可用
#include <stdlib.h> // 支持malloc和free函数
#include <string.h> // 支持memset函数

/***************** 内部变量定义 *****************/

// 多灯带缓冲区定义
// 为每个灯带分配独立的颜色缓冲区
static uint32_t ws2812b_strip_color_buf[WS2812B_STRIP_COUNT][WS2812B_MAX_STRIP_LEDS] = {0};
static uint16_t ws2812b_strip_pwm_buf[WS2812B_STRIP_COUNT][WS2812B_STRIP_DATA_BUFFER_LEN] = {0};

// 多灯带控制结构体实例
WS2812B_Multi_t ws2812b_multi = {0};

/***************** 内部函数声明 *****************/

static void WS2812B_ConvertStripToPWM(uint8_t strip_id);
static void WS2812B_InitStripBuffers(void);
static void WS2812B_FreeStripBuffers(void);  // 添加内存释放函数声明

/***************** 函数定义 *****************/

/**
 * 功能：初始化WS2812B驱动（CubeMX项目中此函数为空）
 */
void WS2812B_Init(void)
{
    // 初始化多灯带系统
    WS2812B_Multi_Init();
}

/**
 * 功能：初始化多灯带系统
 */
void WS2812B_Multi_Init(void)
{
    // 初始化多灯带控制结构体
    ws2812b_multi.current_strip = 0;
    ws2812b_multi.transfer_complete = 1;
    ws2812b_multi.transfer_in_progress = 0;
    
    // 配置每个灯带 - 使用循环分配替代硬编码switch-case
    for (uint8_t i = 0; i < WS2812B_STRIP_COUNT; i++)
    {
        ws2812b_multi.strips[i].strip_id = i;
        ws2812b_multi.strips[i].id = i;  // 设置硬件ID，与strip_id保持一致
        ws2812b_multi.strips[i].is_active = 1;
        ws2812b_multi.strips[i].frameBufferCounter = 0;
        
        // 根据灯带ID设置LED数量和缓冲区大小
        switch (i) {
            case 0:
                ws2812b_multi.strips[i].led_count = WS2812B_STRIP_0_LEDS;
                ws2812b_multi.strips[i].htim = &htim2;
                ws2812b_multi.strips[i].tim_channel = TIM_CHANNEL_1;
                ws2812b_multi.strips[i].hdma = &hdma_tim2_ch1;
                ws2812b_multi.strips[i].channel = 0; // PA0
                break;
            case 1:
                ws2812b_multi.strips[i].led_count = WS2812B_STRIP_1_LEDS;
                ws2812b_multi.strips[i].htim = &htim1;
                ws2812b_multi.strips[i].tim_channel = TIM_CHANNEL_1;
                ws2812b_multi.strips[i].hdma = &hdma_tim1_ch1;
                ws2812b_multi.strips[i].channel = 8; // PA8
                break;
            default:
                break;
        }
        // 静态分配color_buffer和pwm_buffer
        ws2812b_multi.strips[i].color_buffer = ws2812b_strip_color_buf[i];
        ws2812b_multi.strips[i].buffer_size = ws2812b_multi.strips[i].led_count * 24 + WS2812B_RESET_PULSE_LEN;
        ws2812b_multi.strips[i].pwm_buffer = ws2812b_strip_pwm_buf[i];
        // 清零缓冲区
        memset(ws2812b_multi.strips[i].color_buffer, 0, ws2812b_multi.strips[i].led_count * sizeof(uint32_t));
        memset(ws2812b_multi.strips[i].pwm_buffer, 0, ws2812b_multi.strips[i].buffer_size * sizeof(uint16_t));
    }
    
    // 初始化灯带缓冲区
    WS2812B_InitStripBuffers();
}

/**
 * 功能：初始化灯带缓冲区
 */
static void WS2812B_InitStripBuffers(void)
{
    // 循环清零所有灯带的缓冲区
    for (uint8_t i = 0; i < WS2812B_STRIP_COUNT; i++)
    {
        if (ws2812b_multi.strips[i].is_active && 
            ws2812b_multi.strips[i].color_buffer != NULL && 
            ws2812b_multi.strips[i].pwm_buffer != NULL)
        {
            // 清零color_buffer
            memset(ws2812b_multi.strips[i].color_buffer, 0, 
                   ws2812b_multi.strips[i].led_count * sizeof(uint32_t));
            
            // 清零pwm_buffer
            memset(ws2812b_multi.strips[i].pwm_buffer, 0, 
                   ws2812b_multi.strips[i].buffer_size * sizeof(uint16_t));
        }
    }
}

/***************** 多灯带新接口函数定义 *****************/

/**
 * 功能：设置指定灯带指定LED的颜色
 * 参数：
 *   strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 *   led_id —— LED在灯带中的索引（0开始）
 *   red/green/blue —— 各通道分量（0-255）
 */
void WS2812B_SetStripPixelColor(uint8_t strip_id, uint16_t led_id, uint8_t red, uint8_t green, uint8_t blue)
{
    if (strip_id < WS2812B_STRIP_COUNT && ws2812b_multi.strips[strip_id].is_active)
    {
        if (led_id < ws2812b_multi.strips[strip_id].led_count)
        {
            // 将RGB颜色值转换为GRB格式的32位整数
            ws2812b_multi.strips[strip_id].color_buffer[led_id] = RGBtoGRB(red, green, blue);
        }
    }
}

/**
 * 功能：清除指定灯带的所有LED
 * 参数：
 *   strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 */
void WS2812B_ClearStrip(uint8_t strip_id)
{
    if (strip_id < WS2812B_STRIP_COUNT && ws2812b_multi.strips[strip_id].is_active)
    {
        for (uint16_t i = 0; i < ws2812b_multi.strips[strip_id].led_count; i++)
        {
            ws2812b_multi.strips[strip_id].color_buffer[i] = 0;
        }
    }
}

/**
 * 功能：更新指定灯带的显示
 * 参数：
 *   strip_id —— 灯带编号（0~WS2812B_STRIP_COUNT-1）
 */
void WS2812B_UpdateStrip(uint8_t strip_id)
{
    // --- 新增代码：前置检查与总线锁定 ---
    if (ws2812b_multi.transfer_in_progress) {
        return; // 如果有其他灯带正在传输，则本次更新请求被忽略，直接返回
    }
    ws2812b_multi.transfer_in_progress = 1; // 标记开始传输，锁定总线
    // ------------------------------------

    if (strip_id < WS2812B_STRIP_COUNT && ws2812b_multi.strips[strip_id].is_active)
    {
        // 转换颜色数据到PWM数据
        WS2812B_ConvertStripToPWM(strip_id);
        
        // 使用DMA启动PWM信号输出（修正：根据strip_id切换定时器和通道）
        HAL_TIM_PWM_Start_DMA(
            ws2812b_multi.strips[strip_id].htim,
            ws2812b_multi.strips[strip_id].tim_channel,
            (uint32_t*)ws2812b_multi.strips[strip_id].pwm_buffer,
            ws2812b_multi.strips[strip_id].buffer_size
        );
    }
}

/**
 * 功能：更新所有灯带的显示
 */
void WS2812B_UpdateAllStrips(void)
{
    // 暂时使用第一个灯带的更新函数
    // 后续会实现真正的多灯带并行传输
    WS2812B_UpdateStrip(0);
}

/**
 * 功能：获取灯带传输状态
 * 返回值：
 *   1 —— 传输完成
 *   0 —— 传输进行中
 */
uint8_t WS2812B_GetTransferStatus(void)
{
    return ws2812b_multi.transfer_complete;
}

/***************** 内部函数定义 *****************/

/**
 * @brief  将指定灯带的颜色数据转换为PWM比较值
 * @param  strip_id: 灯带ID
 * @retval None
 */
static void WS2812B_ConvertStripToPWM(uint8_t strip_id)
{
    if (strip_id >= WS2812B_STRIP_COUNT || !ws2812b_multi.strips[strip_id].is_active)
    {
        return;
    }
    
    uint32_t color;
    uint16_t i, j;
    uint16_t led_count = ws2812b_multi.strips[strip_id].led_count;
    uint32_t* color_buffer = ws2812b_multi.strips[strip_id].color_buffer;
    uint16_t* pwm_buffer = ws2812b_multi.strips[strip_id].pwm_buffer;

    // 定义'1'码和'0'码对应的定时器比较值 (CCR)
    const uint16_t pwm_high = 58; // '1'码对应的CCR值
    const uint16_t pwm_low  = 29; // '0'码对应的CCR值

    for (i = 0; i < led_count; i++)
    {
        color = color_buffer[i];

        // WS2812B需要24位数据，从高位到低位发送 (MSB first)
        // 数据顺序: G7...G0, R7...R0, B7...B0
        for (j = 0; j < 24; j++)
        {
            // 检查第 (23-j) 位是否为1
            if ((color << j) & 0x800000)
            {
                pwm_buffer[i * 24 + j] = pwm_high; // 发送'1'码
            }
            else
            {
                pwm_buffer[i * 24 + j] = pwm_low;  // 发送'0'码
            }
        }
    }
    
    // PWM缓冲区的最后一部分(WS2812B_RESET_PULSE_LEN)在初始化时已清零，
    // 用于在数据传输后生成复位信号 (持续的低电平)。
}

/**
  * @brief  PWM脉冲发送完成回调函数
  * @param  htim: TIM句柄
  * @retval None
  * @note   此函数在main.c中被HAL库的TIM中断服务例程调用。
  *         当DMA传输完成时，意味着所有颜色数据都已发送，
  *         此时需要停止PWM信号，以确保总线处于稳定的低电平状态，
  *         并为下一次数据传输做准备。
  */
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    // 遍历所有灯带，找到对应定时器的灯带，推进其状态
    for (uint8_t i = 0; i < WS2812B_STRIP_COUNT; i++) {
        if (ws2812b_multi.strips[i].htim == htim) {
            HAL_TIM_PWM_Stop_DMA(ws2812b_multi.strips[i].htim, ws2812b_multi.strips[i].tim_channel);
            // 标记该灯带传输完成（strip级）
            ws2812b_multi.strips[i].transfer_complete = 1;
            ws2812b_multi.strips[i].transfer_in_progress = 0;
            // 释放全局DMA总线锁
            ws2812b_multi.transfer_in_progress = 0;
            break;
        }
    }
}

/**
 * @brief  释放灯带缓冲区内存
 * @param  None
 * @retval None
 */
static void WS2812B_FreeStripBuffers(void)
{
    // 循环释放所有灯带的缓冲区
    for (uint8_t i = 0; i < WS2812B_STRIP_COUNT; i++)
    {
        
    }
}

/*
	程序名	：	WS2812B彩灯控制
	硬件平台：	STM32F103C8T6最小系统板
	引脚定义：	PA0 -> WS2812B DATA
				PB0 -> Key4
				PB9 -> 红外接收
*/
#include "stm32f10x.h"
#include "RCC.h"
#include "Delay.h"
#include "IO.h"
#include "TIM3.h"
#include "WS2812B.h"
#include "Key.h"
#include "LightEffects.h"
#include "USART.h"  // 添加USART头文件
#include "Remote.h"  // 添加新的红外遥控头文件

// 全局变量
uint8_t KeyNum;                // 按键编号
uint8_t ColorLight_Flag;       // 灯效更新标志
uint16_t ColorLight_Time;      // 灯效更新时间

// === 马桶上盖灯效相关静态全局变量 ===
static uint8_t standby_step = 0;           // 当前灯效阶段
static uint8_t standby_breath_count = 0;   // 呼吸循环计数
static uint32_t standby_timer_ms = 0;      // 阶段计时
static uint8_t standby_active = 1;         // 是否处于灯效模式
static LightEffect_State standby_fade_state; // 渐亮/渐灭状态
static ColorParam_t standby_white = {255, 255, 255}; // 100%亮度白色
static uint8_t standby_anim_running = 0;

// === 马桶上盖灯效状态机定义 ===
typedef enum {
    STANDBY_BREATH_IN,    // 渐亮阶段
    STANDBY_BREATH_OUT,   // 渐灭阶段
    STANDBY_BREATH_WAIT,  // 呼吸间等待
    STANDBY_CONSTANT,     // 常亮阶段
    STANDBY_FADEOUT,      // 渐灭阶段
    STANDBY_DONE,         // 完成
    STANDBY_TRANSITION    // 过渡阶段
} StandbyStage_t;

typedef struct {
    StandbyStage_t stage;
    uint8_t breath_count;      // 呼吸循环计数
    uint32_t timer_ms;         // 阶段计时（ms）
    uint8_t is_active;         // 是否处于待机灯效
    LightEffect_State fade_state; // 用于渐亮/渐灭
} StandbyEffect_t;

#define STANDBY_TRANSITION 100
static LightEffect_State color_transition_state;
static ColorParam_t transition_start_color, transition_end_color;

// === 马桶上盖灯效推进函数 ===
void StandbyEffect_Execute(void) {
    static uint8_t last_step = 0xFF;
    if(standby_step != last_step) {
        switch(standby_step) {
            case 0: USART1_Printf("灯效: 2S渐亮阶段\r\n"); break;
            case 1: USART1_Printf("灯效: 2S渐灭阶段\r\n"); break;
            case 2: USART1_Printf("灯效: 2S渐亮到常亮\r\n"); break;
            case 3: USART1_Printf("灯效: 呼吸间隔\r\n"); break;
            case 4: USART1_Printf("灯效: 2S渐灭\r\n"); break;
            case 5: USART1_Printf("灯效: 完成\r\n"); break;
            case 6: USART1_Printf("灯效: 10S常亮计时\r\n"); break;
        }
        last_step = standby_step;
    }
    
    switch(standby_step) {
        case 0: // 呼吸渐亮
            LightEffect_GlobalFadeIn(&standby_fade_state, &standby_white, 2000); // 2s渐亮
            if(!standby_fade_state.is_running) {
                standby_step = 1;
                LightEffect_Init(&standby_fade_state, 255, 255, 255, 2000, 0, LE_DIR_LEFT_TO_RIGHT, LE_TYPE_NORMAL); // 准备渐灭
            }
            break;
        case 1: // 呼吸渐灭
            LightEffect_GlobalFadeOut(&standby_fade_state, &standby_white, 2000); // 2s渐灭
            if(!standby_fade_state.is_running) {
                standby_breath_count++;
                USART1_Printf("灯效: 呼吸循环 %d/3\r\n", standby_breath_count);
                if(standby_breath_count >= 3) {
                    standby_step = 2; // 进入渐亮阶段
                    LightEffect_Init(&standby_fade_state, 0, 0, 0, 2000, 0, LE_DIR_LEFT_TO_RIGHT, LE_TYPE_NORMAL); // 渐亮到常亮
                } else {
                    standby_step = 3;
                    standby_timer_ms = 0;
                }
            }
            break;
        case 2: // 渐亮到常亮
            LightEffect_GlobalFadeIn(&standby_fade_state, &standby_white, 2000); // 2s渐亮
            if(!standby_fade_state.is_running) {
                standby_step = 6; // 进入常亮计时阶段
                standby_timer_ms = 0;
            }
            break;
        case 6: // 常亮计时
            standby_timer_ms += 20;
            if(standby_timer_ms >= 10000) { // 10s
                standby_step = 4;
                LightEffect_Init(&standby_fade_state, 255, 255, 255, 2000, 0, LE_DIR_LEFT_TO_RIGHT, LE_TYPE_NORMAL); // 准备渐灭
            }
            break;
        case 3: // 呼吸间隔
            standby_timer_ms += 20;
            if(standby_timer_ms >= 20) { // 呼吸间隔0.02s
                standby_step = 0;
                LightEffect_Init(&standby_fade_state, 0, 0, 0, 2000, 0, LE_DIR_LEFT_TO_RIGHT, LE_TYPE_NORMAL); // 准备渐亮
            }
            break;
        case 4: // 渐灭
            LightEffect_GlobalFadeOut(&standby_fade_state, &standby_white, 2000); // 2s渐灭
            if(!standby_fade_state.is_running) {
                standby_step = 5;
                LightEffect_AllOff();
            }
            break;
        case 5: // 完成
            standby_anim_running = 0;
            standby_step = 0; // 重置状态机，为下次触发做准备
            USART1_Printf("灯效: 等待下次触发\r\n");
            break;
        case STANDBY_TRANSITION:
            LightEffect_ColorTransition(&color_transition_state, &transition_start_color, &transition_end_color, 200);
            if(color_transition_state.is_running == 0) {
                standby_step = 6;
                standby_timer_ms = 0;
            }
            break;
    }
}

// 函数声明
void MainLoop(void);

// 初始化函数
void Init(void)
{
	RCC_Init();
	Key_Init();
	WS2812B_Init();
	WS2812B_SetBuf(0x000000);
	WS2812B_UpdateBuf();
	TIM3_SetIRQHandler(MainLoop);
	TIM3_Init();
	
	USART1_Init(115200);  // 提高波特率到115200
	USART1_Printf("System initialized\r\n");
	
	// 初始化灯效系统
	LightEffect_System_Init();
	
	// 初始化新的红外遥控功能
	Remote_Init();  // 初始化红外接收
	USART1_Printf("红外遥控初始化完成\r\n");
	
	// 初始化完成
	USART1_Printf("系统初始化完成，开始红外遥控功能\r\n");
}

int main(void)
{
	Init();
	USART1_Printf("System started\r\n");
	
	while(1)
	{
		KeyNum = Key_GetKeyNumber();  // 获取按键值
		static uint8_t lastKeyNum = 0xFF;
		if(KeyNum != lastKeyNum) {
			USART1_Printf("KeyNum=%d\r\n", KeyNum);
			lastKeyNum = KeyNum;
		}
		
		// 处理灯效更新
		if(ColorLight_Flag) {
			ColorLight_Flag = 0;
			ColorLight_Time = 20;
		}
		
		// 红外遥控扫描
		uint8_t remote_key = Remote_Scan();
		if(remote_key) {
			printf("红外按键: 0x%02X\r\n", remote_key);
			
			// 根据参考项目的按键码映射
			switch(remote_key) {
				case 162: // 按键1
					printf("按键1 - 开启灯效\r\n");
					standby_active = 1;
					standby_step = 0;
					standby_timer_ms = 0;
					break;
				case 98:  // 按键2
					printf("按键2 - 红色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0xFF0000);
					WS2812B_UpdateBuf();
					break;
				case 226: // 按键3
					printf("按键3 - 绿色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0x00FF00);
					WS2812B_UpdateBuf();
					break;
				case 34:  // 按键4
					printf("按键4 - 蓝色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0x0000FF);
					WS2812B_UpdateBuf();
					break;
				case 2:   // 按键5
					printf("按键5 - 白色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0xFFFFFF);
					WS2812B_UpdateBuf();
					break;
				case 194: // 按键6
					printf("按键6 - 关闭\r\n");
					standby_active = 0;
					WS2812B_SetBuf(0x000000);
					WS2812B_UpdateBuf();
					break;
				case 224: // 按键7
					printf("按键7 - 紫色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0xFF00FF);
					WS2812B_UpdateBuf();
					break;
				case 168: // 按键8
					printf("按键8 - 青色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0x00FFFF);
					WS2812B_UpdateBuf();
					break;
				case 144: // 按键9
					printf("按键9 - 黄色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0xFFFF00);
					WS2812B_UpdateBuf();
					break;
				case 152: // 按键0
					printf("按键0 - 橙色\r\n");
					standby_active = 1;
					WS2812B_SetBuf(0xFF8000);
					WS2812B_UpdateBuf();
					break;
				default:
					printf("未知按键: 0x%02X\r\n", remote_key);
					break;
			}
		}
		
		// 执行灯效
		if(standby_anim_running) {
			StandbyEffect_Execute();
		}
	}
}

// 定时器中断回调函数
void MainLoop(void)
{
	static uint16_t LoopCount[2];
	LoopCount[0]++;
	if(LoopCount[0] >= 20)
	{
		LoopCount[0] = 0;
		Key_Loop();                // 按键扫描
	}
	LoopCount[1]++;
	if(LoopCount[1] >= ColorLight_Time)
	{
		LoopCount[1] = 0;
		ColorLight_Flag = 1;       // 设置灯效更新标志
	}
}
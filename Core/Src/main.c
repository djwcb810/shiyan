/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "LightEffects.h"
#include "WS2812B.h"
#include "hmi_service.h"
#include "stm32f1xx_hal.h"
#include "gpio.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
// #include "key.h"
#include "Red_nec.h"

// ========== 多灯带动画状态结构体与上下文 ==========
// 动画类型枚举（精简版，仅保留现有strip动画类型）
typedef enum {
    STRIP_EFFECT_NONE = 0,
    STRIP_EFFECT_GLOBAL_FADE,      // 全局渐亮/灭
    STRIP_EFFECT_SEQUENTIAL_FADE,  // 逐点渐亮/灭
    STRIP_EFFECT_COLOR_TRANSITION  // 颜色渐变插值
} StripEffectType_t;

// 多灯带strip动画上下文结构体
typedef struct {
    uint8_t effect_step;
    uint32_t effect_timer;
    LightEffect_State fade_state;
    ColorParam_t color;
    LightEffect_State fade_in_state;
    LightEffect_State fade_out_state;
    ColorParam_t target_color;
    // 新增动画类型与参数
    StripEffectType_t effect_type;    // 当前动画类型
    StripEffectParam_t effect_param;  // 当前动画参数
} StripEffectContext_t;

#define STRIP_COUNT WS2812B_STRIP_COUNT
// static StripEffectContext_t strip_ctx[STRIP_COUNT]; // 其它strip_ctx[]相关代码已全部迁移或删除

// 灯效相关全局变量
ColorParam_t current_color = {255, 255, 255}; // 默认白色，改为全局变量

// 按键相关全局变量
uint8_t KeyNum = 0;  // 按键编号

// 定时器中断相关全局变量
uint8_t ColorLight_Flag = 0;       // 灯效更新标志
uint16_t ColorLight_Time = 20;     // 灯效更新时间

// ================== 灯效时间参数宏定义 ==================
#define FADE_TIME_MS      2000   // 渐变时间（ms）
#define HOLD_TIME_MS      10000  // 常亮保持时间（ms）
#define WAIT_TIME_MS      20     // 等待/间隔时间（ms）
// 可根据需要继续添加其它时间参数

// ================== 灯效状态机阶段枚举 ==================
typedef enum {
    EFFECT_STAGE_IDLE = 0,        // 空闲/待机
    EFFECT_STAGE_FADE_IN,         // 渐亮阶段
    EFFECT_STAGE_HOLD,            // 常亮/保持阶段
    EFFECT_STAGE_FADE_OUT,        // 渐灭阶段
    EFFECT_STAGE_WAIT,            // 等待/间隔阶段
    EFFECT_STAGE_TRANSITION,      // 颜色渐变过渡
    EFFECT_STAGE_COMPLETE         // 动画完成
} EffectStage_t;

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct {
    uint8_t effect_stage;   // 当前动画阶段
    uint32_t effect_timer; // 当前动画计时
    uint8_t effect_type;   // 当前动画类型
    LightEffect_SequentialFade_Param_t seq_fade_in_param;   // 逐点渐亮参数
    LightEffect_SequentialFade_Param_t seq_fade_out_param;  // 逐点渐灭参数
    LightEffect_GlobalFade_Param_t global_fade_in_param;    // 全体渐亮参数
    LightEffect_GlobalFade_Param_t global_fade_out_param;   // 全体渐灭参数
    LightEffect_ColorTransition_Param_t color_trans_param;  // 颜色渐变插值参数
    ColorParam_t color;         // 当前strip颜色参数
    ColorParam_t target_color;  // 目标颜色
} App_Strip_Logic_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

// HMI控制状态结构体
typedef struct {
    uint8_t brightness;  // 亮度 (0-255)
    uint8_t speed;       // 速度 (0-255)
    uint8_t color_index; // 颜色索引
    uint8_t is_on;       // 开关状态 (1:开, 0:关)
} Strip_HMI_State_t;

// 灯带HMI状态数组
volatile Strip_HMI_State_t g_hmi_states[STRIP_COUNT] = {
    {255, 128, 0, 1},  // 灯带0默认值：全亮，中速，颜色索引0，开启
    {255, 128, 0, 1}   // 灯带1默认值：全亮，中速，颜色索引0，开启
};

// 预设颜色调色板
const ColorParam_t g_color_palette[] = {
    {255, 0, 0},     // 红色
    {0, 255, 0},     // 绿色
    {0, 0, 255},     // 蓝色
    {255, 255, 255}  // 白色
};

/* USER CODE END PV */
/* HMI控制变量 */
volatile uint8_t g_strip0_brightness = 255; // 灯带0亮度 (0-255)
volatile uint8_t g_strip0_is_on = 1;      // 灯带0开关 (1=开, 0=关)
uint8_t g_rx_byte;                        // 串口接收字节缓冲区

App_Strip_Logic_t app_strip_logic[STRIP_COUNT]; // 应用层灯效逻辑状态数组
volatile uint8_t g_scheduler_flag = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static uint8_t next_strip_to_update = 0;

// --- HMI Command Handlers (Single Responsibility) ---

// --- 灯带0命令处理函数 ---
void HMI_Strip0_SetBrightness(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[0].brightness = data[0];
        printf("Set strip 0 brightness to: %d\r\n", data[0]);
    } else {
        printf("Error: Invalid brightness command length %d\r\n", len);
    }
}

void HMI_Strip0_SetSpeed(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[0].speed = data[0];
        printf("Set strip 0 speed to: %d\r\n", data[0]);
    } else {
        printf("Error: Invalid speed command length %d\r\n", len);
    }
}

void HMI_Strip0_SetColorIndex(uint8_t* data, uint16_t len) {
    if (len == 1) {
        if (data[0] < (sizeof(g_color_palette) / sizeof(ColorParam_t))) {
            g_hmi_states[0].color_index = data[0];
            printf("Set strip 0 color index to: %d\r\n", data[0]);
        } else {
            printf("Error: Invalid color index %d\r\n", data[0]);
        }
    } else {
        printf("Error: Invalid color index command length %d\r\n", len);
    }
}

void HMI_Strip0_SetSwitch(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[0].is_on = (data[0] == 0x01);
        printf("Turn strip 0 %s\r\n", data[0] ? "ON" : "OFF");
    } else {
        printf("Error: Invalid switch command length %d\r\n", len);
    }
}

// --- 灯带1命令处理函数 ---
void HMI_Strip1_SetBrightness(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[1].brightness = data[0];
        printf("Set strip 1 brightness to: %d\r\n", data[0]);
    } else {
        printf("Error: Invalid brightness command length %d\r\n", len);
    }
}

void HMI_Strip1_SetSpeed(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[1].speed = data[0];
        printf("Set strip 1 speed to: %d\r\n", data[0]);
    } else {
        printf("Error: Invalid speed command length %d\r\n", len);
    }
}

void HMI_Strip1_SetColorIndex(uint8_t* data, uint16_t len) {
    if (len == 1) {
        if (data[0] < (sizeof(g_color_palette) / sizeof(ColorParam_t))) {
            g_hmi_states[1].color_index = data[0];
            printf("Set strip 1 color index to: %d\r\n", data[0]);
        } else {
            printf("Error: Invalid color index %d\r\n", data[0]);
        }
    } else {
        printf("Error: Invalid color index command length %d\r\n", len);
    }
}

void HMI_Strip1_SetSwitch(uint8_t* data, uint16_t len) {
    if (len == 1) {
        g_hmi_states[1].is_on = (data[0] == 0x01);
        printf("Turn strip 1 %s\r\n", data[0] ? "ON" : "OFF");
    } else {
        printf("Error: Invalid switch command length %d\r\n", len);
    }
}

// --- HMI Command Table (Final Version) ---
const HMI_CommandMapping_t hmi_commands[] = {
    // 灯带0命令
    {0x01, HMI_Strip0_SetBrightness},  // 设置亮度
    {0x02, HMI_Strip0_SetSpeed},       // 设置速度
    {0x03, HMI_Strip0_SetColorIndex},  // 设置颜色索引
    {0x05, HMI_Strip0_SetSwitch},      // 开关控制
    
    // 灯带1命令
    {0x11, HMI_Strip1_SetBrightness},  // 设置亮度
    {0x12, HMI_Strip1_SetSpeed},       // 设置速度
    {0x13, HMI_Strip1_SetColorIndex},  // 设置颜色索引
    {0x15, HMI_Strip1_SetSwitch}       // 开关控制
};
const uint16_t hmi_command_count = sizeof(hmi_commands) / sizeof(HMI_CommandMapping_t);



static void Effect_GlobalFade_Loop(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    switch(strip_logic->effect_stage) {
        case EFFECT_STAGE_FADE_IN:
            if (LightEffect_GlobalFadeIn_Strip(strip_hw, &strip_logic->global_fade_in_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_HOLD;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_HOLD:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 2000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_OUT;
            }
            break;
        case EFFECT_STAGE_FADE_OUT:
            if (LightEffect_GlobalFadeOut_Strip(strip_hw, &strip_logic->global_fade_out_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_WAIT;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_WAIT:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 1000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            }
            break;
        default:
            strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            break;
    }
}

static void Effect_SequentialFade_Loop(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    switch(strip_logic->effect_stage) {
        case EFFECT_STAGE_FADE_IN:
            if (LightEffect_SequentialFadeIn_Strip(strip_hw, &strip_logic->seq_fade_in_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_HOLD;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_HOLD:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 2000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_OUT;
            }
            break;
        case EFFECT_STAGE_FADE_OUT:
            if (LightEffect_SequentialFadeOut_Strip(strip_hw, &strip_logic->seq_fade_out_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_WAIT;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_WAIT:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 1000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            }
            break;
        default:
            strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            break;
    }
}

static void ExecuteEffect(void)
{
    uint8_t i = next_strip_to_update;
    WS2812B_Strip_t* strip_hw = &ws2812b_multi.strips[i];
    App_Strip_Logic_t* strip_logic = &app_strip_logic[i];

    // 根据当前灯带被分配的灯效类型，调用对应的脚本函数
    switch (strip_logic->effect_type)
    {
        case STRIP_EFFECT_GLOBAL_FADE:
        Effect_GlobalFade_Loop(strip_hw, strip_logic);
            break;
        
        case STRIP_EFFECT_SEQUENTIAL_FADE:
        Effect_SequentialFade_Loop(strip_hw, strip_logic);
            break;

        // 以后在这里添加新的case即可，非常方便
        case STRIP_EFFECT_NONE:
        default:
            break;
    }

    // 轮询逻辑保持不变
    next_strip_to_update = (next_strip_to_update + 1) % STRIP_COUNT;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE BEGIN 2 */
  /* Initialize all configured peripherals */
  // 1. 基础外设初始化
  MX_GPIO_Init();
  MX_DMA_Init();
  
  // 2. 定时器初始化（按依赖关系排序）
  MX_TIM1_Init();  // 高级定时器
  MX_TIM2_Init();  // 通用定时器
  MX_TIM3_Init();  // 通用定时器（用于系统节拍）
  MX_TIM4_Init();  // 通用定时器
  
  // 3. 通信外设初始化
  MX_USART1_UART_Init();
  
  // 4. 启动定时器中断（如果需要）
  HAL_TIM_Base_Start_IT(&htim3);
  
  // 5. 等待外设稳定
  HAL_Delay(100);
  
  // 6. 初始化HMI服务
  HMI_Service_Init(hmi_commands, hmi_command_count);
  HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
  printf("HMI服务初始化完成...\r\n");
  
  // 7. 红外接收初始化
  hx1838_cap_start();
  printf("红外接收初始化完成，等待信号...\r\n");
  
  // 8. 灯效初始化
  WS2812B_Init();
  printf("WS2812B灯带初始化完成...\r\n");
  
  // ========== 多灯带动画参数初始化 ==========
  for (uint8_t i = 0; i < STRIP_COUNT; i++) {
      // 逻辑状态初始化
      if (i == 0) {
          app_strip_logic[i].effect_type = STRIP_EFFECT_GLOBAL_FADE;
          app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
          app_strip_logic[i].color = (ColorParam_t){255, 0, 0}; // 红色
      } else if (i == 1) {
          app_strip_logic[i].effect_type = STRIP_EFFECT_SEQUENTIAL_FADE;
          app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
          app_strip_logic[i].color = (ColorParam_t){0, 0, 255}; // 蓝色
      } else {
          app_strip_logic[i].effect_type = STRIP_EFFECT_GLOBAL_FADE;
          app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
          app_strip_logic[i].color = (ColorParam_t){0, 255, 0}; // 其它灯带绿色
      }
      app_strip_logic[i].effect_timer = 0;
      app_strip_logic[i].target_color = app_strip_logic[i].color;
      // 初始化全体渐亮参数
      app_strip_logic[i].global_fade_in_param.fade_time = 2000;
      app_strip_logic[i].global_fade_in_param.target_color = app_strip_logic[i].color;
      memset(&app_strip_logic[i].global_fade_in_param.state, 0, sizeof(LightEffect_State));
      // 初始化全体渐灭参数
      app_strip_logic[i].global_fade_out_param.fade_time = 2000;
      app_strip_logic[i].global_fade_out_param.start_color = app_strip_logic[i].color;
      memset(&app_strip_logic[i].global_fade_out_param.state, 0, sizeof(LightEffect_State));
      // 初始化逐点渐亮参数
      app_strip_logic[i].seq_fade_in_param.fade_time = 100;
      app_strip_logic[i].seq_fade_in_param.target_color_in = app_strip_logic[i].color;
      app_strip_logic[i].seq_fade_in_param.start_color_in = (ColorParam_t){0, 0, 0};  // 从黑色开始
      memset(&app_strip_logic[i].seq_fade_in_param.state, 0, sizeof(LightEffect_State)); // 先清零
      app_strip_logic[i].seq_fade_in_param.state.direction = LE_DIR_LEFT_TO_RIGHT; // 渐亮方向：从左到右
      
      // 初始化逐点渐灭参数
      app_strip_logic[i].seq_fade_out_param.fade_time = 100;
      app_strip_logic[i].seq_fade_out_param.target_color_in = (ColorParam_t){0, 0, 0};  // 目标为黑色
      app_strip_logic[i].seq_fade_out_param.start_color_in = app_strip_logic[i].color;  // 从当前颜色开始
      memset(&app_strip_logic[i].seq_fade_out_param.state, 0, sizeof(LightEffect_State)); // 先清零
      app_strip_logic[i].seq_fade_out_param.state.direction = LE_DIR_RIGHT_TO_LEFT; // 渐灭方向：从右到左（与渐亮相反）
      // 初始化颜色渐变插值参数
      app_strip_logic[i].color_trans_param.fade_time_ms = 2000;
      app_strip_logic[i].color_trans_param.start_color = app_strip_logic[i].color;
      app_strip_logic[i].color_trans_param.end_color = app_strip_logic[i].color;
      memset(&app_strip_logic[i].color_trans_param.state, 0, sizeof(LightEffect_State));
      // --- 保留硬件相关初始化（如有） ---
      // 其它硬件相关初始化可继续保留在ws2812b_multi.strips[i]内
  }

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // ====== 按键处理 ======
    // KeyNum = Key_GetKeyNumber();
    // if(KeyNum != 0) {
    //     // 处理按键功能
    //     switch(KeyNum) {
    //         case 3: // KEY3 - 切换灯带1为逐点渐变
    //             printf("按键KEY3按下 - 灯带1切换为逐点渐变\r\n");
    //             app_strip_logic[1].effect_type = STRIP_EFFECT_SEQUENTIAL_FADE;
    //             app_strip_logic[1].effect_stage = EFFECT_STAGE_FADE_IN;
    //             app_strip_logic[1].effect_timer = 0;
    //             break;
    //         case 4: // KEY4 - 切换灯带1为全局渐变
    //             printf("按键KEY4按下 - 灯带1切换为全局渐变\r\n");
    //             app_strip_logic[1].effect_type = STRIP_EFFECT_GLOBAL_FADE;
    //             app_strip_logic[1].effect_stage = EFFECT_STAGE_FADE_IN;
    //             app_strip_logic[1].effect_timer = 0;
    //             break;
    //         default:
    //             printf("未知按键: KEY%d\r\n", KeyNum);
    //             break;
    //     }
    // }
    
    // ====== 红外接收主循环 ======
    HX1838_demo();
    
    // ====== 灯效调度器主循环 ======
    if(g_scheduler_flag)
    {
        // 同步HMI状态到灯效参数
        for (int i = 0; i < STRIP_COUNT; i++) {
            // 1. 从调色板获取HMI选择的颜色
            ColorParam_t hmi_color = g_color_palette[g_hmi_states[i].color_index];
            
            // 2. 更新灯效逻辑结构体中的颜色参数
            app_strip_logic[i].color = hmi_color;
            app_strip_logic[i].global_fade_in_param.target_color = hmi_color;
            app_strip_logic[i].global_fade_out_param.start_color = hmi_color;
            app_strip_logic[i].seq_fade_in_param.target_color_in = hmi_color;
            app_strip_logic[i].seq_fade_out_param.start_color_in = hmi_color;
            
            // 3. 更新颜色过渡参数
            app_strip_logic[i].color_trans_param.start_color = app_strip_logic[i].color;
            app_strip_logic[i].color_trans_param.target_color = hmi_color;
            
            // 4. 如果颜色发生变化，重置动画状态
            if (app_strip_logic[i].color.r != hmi_color.r || 
                app_strip_logic[i].color.g != hmi_color.g || 
                app_strip_logic[i].color.b != hmi_color.b) {
                app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
                app_strip_logic[i].effect_timer = 0;
            }
        }
        
        g_scheduler_flag = 0;  // 清除标志位
        ExecuteEffect();       // 调用灯效调度器
    }
  }
  /* USER CODE END 3 */
}

/**
 * @brief 定时器中断回调函数 - 处理按键扫描和灯效更新
 * @param 无
 * @retval 无
 * @note 每20ms调用一次，用于按键扫描和灯效更新标志设置
 */
void MainLoop(void)
{
    static uint16_t LoopCount[2];
    // 按键扫描计数
    // LoopCount[0]++;
    // if(LoopCount[0] >= 20)  // 每20ms扫描一次按键
    // {
    //     LoopCount[0] = 0;
    //     Key_Loop();  // 按键扫描
    // }
    // 灯效调度器心跳
    g_scheduler_flag = 1;  // 每20ms设置一次调度器标志位
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

/* USER CODE BEGIN 4 */
/**
  * @brief  串口接收完成回调函数
  * @param  huart: UART句柄
  * @retval 无
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        // 将接收到的字节交给HMI服务解析
        HMI_Service_ParseByte(g_rx_byte);
        // 重新启动接收中断
        HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
    }
}
/* USER CODE END 4 */

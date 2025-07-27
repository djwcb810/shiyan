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
#include "stm32f1xx_hal.h"
#include "gpio.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "key.h" // 启用按键头文件
// #include "Red_nec.h"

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
    LightEffect_SequentialFade_Param_t seq_fade_param;      // 逐点渐亮/渐灭参数
    LightEffect_GlobalFade_Param_t global_fade_param;       // 全体渐亮/渐灭参数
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

/* USER CODE BEGIN PV */
App_Strip_Logic_t app_strip_logic[STRIP_COUNT]; // 应用层灯效逻辑状态数组
volatile uint8_t g_scheduler_flag = 0;
// --- 新增代码 开始 ---
static volatile uint8_t g_update_led_flag = 1; // LED更新标志, 初始为1, 让上电时更新一次
// --- 新增代码 结束 ---

// 定义颜色循环列表 (使用RGBtoGRB函数转换)
static const uint32_t g_color_palette[] = {
		RGBtoGRB(50, 0, 255), // 蓝
		RGBtoGRB(255,   0,   0), // 绿 		
		RGBtoGRB(50,   255, 0),   // Green	
		RGBtoGRB(0, 255, 0),   // Yellow
};
static uint8_t g_color_index = 0; // 当前颜色索引

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static uint8_t next_strip_to_update = 0;

static void Effect_GlobalFade_Loop(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    // 检查是否需要更新LED，并且检查驱动是否空闲
    if (g_update_led_flag && ws2812b_multi.transfer_in_progress == 0)
    {
        g_update_led_flag = 0; // 清除标志位
        // 只针对0号灯带
        LightEffect_AllOn_Strip(0, g_color_palette[g_color_index]);
    }
}

static void Effect_SequentialFade_Loop(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    // 此处内容已清空
}

static void ExecuteEffect(void)
{
    // 只处理0号灯带
    uint8_t i = 0;
    WS2812B_Strip_t* strip_hw = &ws2812b_multi.strips[i];
    App_Strip_Logic_t* strip_logic = &app_strip_logic[i];
    switch (strip_logic->effect_type)
    {
        case STRIP_EFFECT_GLOBAL_FADE:
            Effect_GlobalFade_Loop(strip_hw, strip_logic);
            break;
        default:
            break;
    }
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

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM2_Init();
  MX_TIM1_Init();  // 添加TIM1初始化
  MX_USART1_UART_Init();
  MX_TIM4_Init();  // 初始化TIM4
  MX_TIM3_Init();  // 初始化TIM3（新增）
  HAL_TIM_Base_Start_IT(&htim3); // 启动TIM3定时器中断（新增）
  // 其它CubeMX生成的初始化...

  // 等待串口稳定
  HAL_Delay(100);
  
  // ====== 按键初始化 ======
  Key_Init(); // 启用按键初始化
  printf("主程序初始化完成，开始主循环...\r\n");

  // ====== 红外接收初始化 ======
  // hx1838_cap_start(); // 注释掉红外初始化
  // printf("红外接收初始化完成，等待信号...\r\n"); // 注释掉红外初始化

  // ====== 灯效初始化 ======
  WS2812B_Init();
  
  // ========== 多灯带动画参数初始化 ==========
  // ========== 设置灯带初始状态 ==========
  // 设置0号灯带的模式为我们复用的模式
  app_strip_logic[0].effect_type = STRIP_EFFECT_GLOBAL_FADE;
  g_update_led_flag = 1; // 触发一次初始更新
  ExecuteEffect();       // 立即执行一次，设置上电颜色
  g_update_led_flag = 0; // 清除标志，防止在主循环开始前重复执行
  // for (uint8_t i = 0; i < STRIP_COUNT; i++) {
  //     // 逻辑状态初始化
  //     if (i == 0) {
  //         app_strip_logic[i].effect_type = STRIP_EFFECT_GLOBAL_FADE;
  //         app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
  //         app_strip_logic[i].color = (ColorParam_t){255, 0, 0}; // 红色
  //     } else if (i == 1) {
  //         app_strip_logic[i].effect_type = STRIP_EFFECT_SEQUENTIAL_FADE;
  //         app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
  //         app_strip_logic[i].color = (ColorParam_t){0, 0, 255}; // 蓝色
  //     } else {
  //         app_strip_logic[i].effect_type = STRIP_EFFECT_GLOBAL_FADE;
  //         app_strip_logic[i].effect_stage = EFFECT_STAGE_FADE_IN;
  //         app_strip_logic[i].color = (ColorParam_t){0, 255, 0}; // 其它灯带绿色
  //     }
  //     app_strip_logic[i].effect_timer = 0;
  //     app_strip_logic[i].target_color = app_strip_logic[i].color;
  //     // 初始化全体渐变参数
  //     app_strip_logic[i].global_fade_param.fade_time = 2000;
  //     app_strip_logic[i].global_fade_param.target_color = app_strip_logic[i].color;
  //     app_strip_logic[i].global_fade_param.start_color = app_strip_logic[i].color;
  //     memset(&app_strip_logic[i].global_fade_param.state, 0, sizeof(LightEffect_State));
  //     // 初始化逐点渐变参数
  //     app_strip_logic[i].seq_fade_param.fade_time = 100;
  //     app_strip_logic[i].seq_fade_param.direction = LE_DIR_LEFT_TO_RIGHT;
  //     app_strip_logic[i].seq_fade_param.target_color_in = app_strip_logic[i].color;
  //     app_strip_logic[i].seq_fade_param.start_color_in = app_strip_logic[i].color;
  //     memset(&app_strip_logic[i].seq_fade_param.state, 0, sizeof(LightEffect_State));
  //     // 初始化颜色渐变插值参数
  //     app_strip_logic[i].color_trans_param.fade_time_ms = 2000;
  //     app_strip_logic[i].color_trans_param.start_color = app_strip_logic[i].color;
  //     app_strip_logic[i].color_trans_param.end_color = app_strip_logic[i].color;
  //     memset(&app_strip_logic[i].color_trans_param.state, 0, sizeof(LightEffect_State));
  //     // --- 保留硬件相关初始化（如有） ---
  //     // 其它硬件相关初始化可继续保留在ws2812b_multi.strips[i]内
  // }

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // ====== 按键处理 ======
    KeyNum = Key_GetKeyNumber();
    if(KeyNum != 0) {
        printf("主循环收到按键事件: KEY%d\r\n", KeyNum);
        switch(KeyNum) {
            case 1: // KEY1 - 触摸开关，切换颜色
                g_color_index++;
                if (g_color_index >= sizeof(g_color_palette)/sizeof(g_color_palette[0])) {
                    g_color_index = 0;
                }
                g_update_led_flag = 1; // 设置更新标志，而不是直接调用函数
                printf("触摸开关KEY1触发 - 切换颜色到索引%d\r\n", g_color_index);
                break;
            case 4: // KEY4 - 机械按键，切换颜色
                g_color_index++;
                if (g_color_index >= sizeof(g_color_palette)/sizeof(g_color_palette[0])) {
                    g_color_index = 0;
                }
                g_update_led_flag = 1; // 设置更新标志，而不是直接调用函数
                printf("按键KEY4按下 - 切换颜色到索引%d\r\n", g_color_index);
                break;
            default:
                printf("未知按键编号: %d\r\n", KeyNum);
                break;
        }
    }
    
    // ====== 红外接收主循环 ======
    // HX1838_demo(); // 注释掉
    
    // ====== 灯效调度器主循环 ======
    if(g_scheduler_flag)
    {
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
 * @note 此函数由TIM3驱动，每20ms调用一次
 */
void MainLoop(void)
{
    // 每20ms，我们做两件事：
    // 1. 扫描一次按键
    Key_Loop();
    // 2. 设置一次灯效调度器标志位
    g_scheduler_flag = 1;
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

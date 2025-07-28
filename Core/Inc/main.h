/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

// HMI控制状态结构体
typedef struct {
    uint8_t brightness;  // 亮度 (0-255)
    uint8_t speed;       // 速度 (0-255)
    uint8_t color_index; // 颜色索引
    uint8_t is_on;       // 开关状态 (1:开, 0:关)
} Strip_HMI_State_t;

// 颜色参数结构体
typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} ColorParam_t;

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
void MainLoop(void);

// HMI状态全局变量
extern volatile Strip_HMI_State_t g_hmi_states[2];  // 2条灯带

extern const ColorParam_t g_color_palette[];  // 颜色调色板
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/

/* USER CODE BEGIN Private defines */
#define STRIP_COUNT WS2812B_STRIP_COUNT
#define THIS_MCU_ID 0x01 // 定义当前MCU的ID
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

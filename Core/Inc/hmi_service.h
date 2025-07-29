/**
  ******************************************************************************
  * @file    hmi_service.h
  * @brief   HMI服务模块头文件 - 提供串口命令解析和分发功能
  * 
  * @note    本模块负责处理HMI串口通信协议，实现命令的接收、解析和分发。
  *          采用状态机设计，支持帧头、命令ID、数据长度、数据内容和校验的完整帧格式。
  * 
  * @version V1.0.0
  * @date    2025-07-24
  * 
  * @copyright (c) 2025 STMicroelectronics.
  *            保留所有权利。
  *            
  *            本软件根据许可证条款提供。
  *            有关详细信息，请参阅根目录中的LICENSE文件。
  *            如果没有随本软件提供LICENSE文件，则按"原样"提供。
  *
  ******************************************************************************
  */

/* 防止递归包含 --------------------------------------*/
#ifndef __HMI_SERVICE_H
#define __HMI_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

/* 包含头文件 ----------------------------------------*/
#include "main.h"
#include "stm32f1xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* 导出类型定义 --------------------------------------*/

/* HMI协议帧格式定义 */
#define HMI_HEADER1         0x55    // 帧头1
#define HMI_HEADER2         0xAA    // 帧头2
#define HMI_TAIL1           0x0D    // 帧尾1 (CR)
#define HMI_TAIL2           0x0A    // 帧尾2 (LF)

/* 导出变量声明 */
extern uint8_t g_rx_byte;  // 串口接收字节缓冲区

/**
  * @brief  HMI属性类型枚举
  */
typedef enum {
    HMI_PROPERTY_BRIGHTNESS = 0,  // 亮度属性
    HMI_PROPERTY_SPEED,          // 速度属性
    HMI_PROPERTY_COLOR_INDEX     // 颜色索引属性
} HMI_PropertyType_t;

/**
  * @brief  状态更新回调函数指针类型
  * @param  strip_id: 灯带ID (0或1)
  * @param  property: 属性类型 (亮度/速度/颜色索引)
  * @param  value: 属性值
  * @retval 无
  */
typedef void (*HMI_StateUpdateCallback_t)(uint8_t strip_id, HMI_PropertyType_t property, uint8_t value);

/**
  * @brief  命令处理函数指针类型
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
typedef void (*HMI_CommandHandler_t)(uint8_t* data, uint16_t len);

/**
  * @brief  命令映射结构体
  */
typedef struct {
    uint8_t cmd_id;                // 命令ID
    HMI_CommandHandler_t handler;  // 命令处理函数
} HMI_CommandMapping_t;

/**
  * @brief  帧解析状态枚举
  */
typedef enum {
    HMI_STATE_WAIT_HEADER1,    // 等待帧头1 (0x55)
    HMI_STATE_WAIT_HEADER2,    // 等待帧头2 (0xAA)
    HMI_STATE_WAIT_CMD,        // 等待命令ID
    HMI_STATE_WAIT_LEN,        // 等待数据长度
    HMI_STATE_WAIT_DATA,       // 等待数据
    HMI_STATE_WAIT_CHECKSUM,   // 等待校验和
    HMI_STATE_WAIT_TAIL1,      // 等待帧尾1 (0x0D)
    HMI_STATE_WAIT_TAIL2       // 等待帧尾2 (0x0A)
} HMI_ParserState_t;

/**
  * @brief  HMI解析器上下文结构体
  */
typedef struct {
    HMI_ParserState_t state;   // 当前解析状态
    uint8_t cmd_id;            // 当前命令ID
    uint8_t data_len;          // 数据长度
    uint8_t data[64];          // 数据缓冲区
    uint8_t data_index;        // 数据索引
    uint8_t checksum;          // 校验和
} HMI_ParserContext_t;

/* 导出常量定义 --------------------------------------*/
#define HMI_HEADER1         0x55    // 帧头1
#define HMI_HEADER2         0xAA    // 帧头2
#define HMI_TAIL1           0x0D    // 帧尾1 (CR)
#define HMI_TAIL2           0x0A    // 帧尾2 (LF)
#define HMI_MAX_DATA_LEN    64      // 最大数据长度

/* 导出宏定义 ----------------------------------------*/

/* 导出函数原型 --------------------------------------*/

/**
  * @brief  初始化HMI服务
  * @param  huart: UART句柄
  * @retval 无
  */
void HMI_Service_Init(UART_HandleTypeDef *huart);

/**
  * @brief  解析接收到的字节
  * @param  byte: 接收到的字节
  * @retval 无
  * @note   需要在串口接收中断中调用此函数
  */
void HMI_Service_ParseByte(uint8_t byte);

/**
  * @brief  发送响应帧
  * @param  cmd_id: 命令ID
  * @param  data: 响应数据指针
  * @param  len: 响应数据长度
  * @retval 无
  */
void HMI_SendResponse(uint8_t cmd_id, const uint8_t* data, uint16_t len);

/**
  * @brief  注册状态更新回调函数
  * @param  callback: 回调函数指针
  * @retval 无
  * @note   此函数用于注册状态更新时的回调函数
  */
void HMI_Service_RegisterCallback(HMI_StateUpdateCallback_t callback);

/**
  * @brief  获取指定灯带的HMI控制状态
  * @param  strip_id: 灯带ID
  * @retval 指向该灯带控制状态的只读指针
  * @note   此函数供应用层查询HMI的意图
  */
const Strip_Control_State_t* HMI_GetControlState(uint8_t strip_id);

#ifdef __cplusplus
}
#endif

#endif /* __HMI_SERVICE_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/

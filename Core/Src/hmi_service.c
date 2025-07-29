/**
  ******************************************************************************
  * @file    hmi_service.c
  * @brief   HMI服务模块实现 - 提供串口命令解析和分发功能
  * 
  * @note    本模块实现了一个基于状态机的串口协议解析器，支持完整的帧格式：
  *          [帧头1][帧头2][命令ID][数据长度][数据...][校验和][帧尾1][帧尾2]
  *          其中：
  *          - 帧头1: 0x55
  *          - 帧头2: 0xAA
  *          - 命令ID: 1字节
  *          - 数据长度: 1字节，表示后续数据长度(0-255)
  *          - 数据: N字节，具体内容由命令决定
  *          - 校验和: 1字节，从命令ID到数据结束的异或校验
  *          - 帧尾1: 0x0D (CR)
  *          - 帧尾2: 0x0A (LF)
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

/* 包含头文件 ----------------------------------------*/
#include "hmi_service.h"
#include "main.h"  // 为了访问 THIS_MCU_ID
#include "usart.h"
#include <string.h>

/* 私有宏定义 ----------------------------------------*/
#define HMI_RX_BUFFER_SIZE    64  // 接收缓冲区大小

/* 私有变量定义 -------------------------------------*/
static HMI_ParserContext_t hmi_parser;                // HMI解析器上下文
static const HMI_CommandMapping_t* hmi_cmd_table;     // 命令映射表指针
static uint16_t hmi_cmd_table_size;                   // 命令映射表大小
static HMI_StateUpdateCallback_t hmi_state_update_callback = NULL; // 状态更新回调函数
uint8_t g_rx_byte;                                    // 串口接收字节缓冲区

/* 私有函数声明 --------------------------------------*/
static uint8_t CalculateChecksum(const uint8_t *data, uint16_t len);
static void ProcessFrame(void);
static void SendAck(uint8_t cmd_id, uint8_t status);
static void HMI_UpdateState(uint8_t strip_id, HMI_PropertyType_t property, uint8_t value);

/* HMI命令处理函数声明 */
static void HMI_Strip0_SetBrightness(uint8_t* data, uint16_t len);
static void HMI_Strip0_SetSpeed(uint8_t* data, uint16_t len);
static void HMI_Strip0_SetColorIndex(uint8_t* data, uint16_t len);
static void HMI_Strip1_SetBrightness(uint8_t* data, uint16_t len);
static void HMI_Strip1_SetSpeed(uint8_t* data, uint16_t len);
static void HMI_Strip1_SetColorIndex(uint8_t* data, uint16_t len);

/* 私有函数实现 --------------------------------------*/

/**
  * @brief  内部辅助函数：更新状态并触发回调
  * @param  strip_id: 灯带ID (0或1)
  * @param  property: 属性类型
  * @param  value: 属性值
  * @retval 无
  */
static void HMI_UpdateState(uint8_t strip_id, HMI_PropertyType_t property, uint8_t value)
{
    if (hmi_state_update_callback != NULL) {
        hmi_state_update_callback(strip_id, property, value);
    }
}

/**
  * @brief  灯带0亮度设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip0_SetBrightness(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(0, HMI_PROPERTY_BRIGHTNESS, data[0]);
    }
}

/**
  * @brief  灯带0速度设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip0_SetSpeed(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(0, HMI_PROPERTY_SPEED, data[0]);
    }
}

/**
  * @brief  灯带0颜色索引设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip0_SetColorIndex(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(0, HMI_PROPERTY_COLOR_INDEX, data[0]);
    }
}

/**
  * @brief  灯带1亮度设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip1_SetBrightness(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(1, HMI_PROPERTY_BRIGHTNESS, data[0]);
    }
}

/**
  * @brief  灯带1速度设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip1_SetSpeed(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(1, HMI_PROPERTY_SPEED, data[0]);
    }
}

/**
  * @brief  灯带1颜色索引设置命令处理函数
  * @param  data: 命令数据指针
  * @param  len: 数据长度
  * @retval 无
  */
static void HMI_Strip1_SetColorIndex(uint8_t* data, uint16_t len) {
    if (len == 1) {
        HMI_UpdateState(1, HMI_PROPERTY_COLOR_INDEX, data[0]);
    }
}

// --- HMI Command Table (V3.0 Protocol) ---
const HMI_CommandMapping_t hmi_commands[] = {
    // 灯带0命令
    {0x01, HMI_Strip0_SetBrightness},  // 设置亮度
    {0x02, HMI_Strip0_SetSpeed},       // 设置速度
    {0x03, HMI_Strip0_SetColorIndex},  // 设置颜色索引/开关翻转
    
    // 灯带1命令
    {0x11, HMI_Strip1_SetBrightness},  // 设置亮度
    {0x12, HMI_Strip1_SetSpeed},       // 设置速度
    {0x13, HMI_Strip1_SetColorIndex}   // 设置颜色索引/开关翻转
};

const uint16_t hmi_command_count = sizeof(hmi_commands) / sizeof(HMI_CommandMapping_t);

/**
  * @brief  初始化HMI服务
  * @param  huart: UART句柄
  * @retval 无
  */
void HMI_Service_Init(UART_HandleTypeDef *huart)
{
    // 初始化解析器状态
    memset(&hmi_parser, 0, sizeof(hmi_parser));
    hmi_parser.state = HMI_STATE_WAIT_HEADER1;
    
    // 设置命令映射表
    hmi_cmd_table = hmi_commands;
    hmi_cmd_table_size = hmi_command_count;
    
    // 初始化串口接收
    HAL_UART_Receive_IT(huart, &g_rx_byte, 1);
}

/**
  * @brief  解析接收到的字节
  * @param  byte: 接收到的字节
  * @retval 无
  * @note   需要在串口接收中断中调用此函数
  */
void HMI_Service_ParseByte(uint8_t byte)
{
    switch (hmi_parser.state)
    {
        case HMI_STATE_WAIT_HEADER1:
            if (byte == HMI_HEADER1) {
                hmi_parser.state = HMI_STATE_WAIT_HEADER2;
                hmi_parser.checksum = 0;  // 重置校验和
            }
            break;
            
        case HMI_STATE_WAIT_HEADER2:
            if (byte == HMI_HEADER2) {
                hmi_parser.state = HMI_STATE_WAIT_CMD;
            } else {
                hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 错误，重新开始
            }
            break;
            
        case HMI_STATE_WAIT_CMD:
            hmi_parser.cmd_id = byte;
            hmi_parser.checksum ^= byte;  // 计算校验和
            hmi_parser.state = HMI_STATE_WAIT_LEN;
            break;
            
        case HMI_STATE_WAIT_LEN:
        {
            // 解析MCU ID和数据长度
            uint8_t target_mcu_id = (byte >> 4) & 0x0F;
            uint8_t data_len = byte & 0x0F;
            
            // 检查MCU ID是否匹配
            if (target_mcu_id != THIS_MCU_ID) {
                // ID不匹配，静默忽略此命令，回到初始状态
                hmi_parser.state = HMI_STATE_WAIT_HEADER1;
                break;
            }
            
            // MCU ID匹配，继续处理
            hmi_parser.data_len = data_len;
            hmi_parser.checksum ^= byte;  // 计算校验和
            hmi_parser.data_index = 0;
            
            if (hmi_parser.data_len > 0) {
                if (hmi_parser.data_len <= HMI_MAX_DATA_LEN) {
                    hmi_parser.state = HMI_STATE_WAIT_DATA;
                } else {
                    hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 数据长度错误，重新开始
                }
            } else {
                hmi_parser.state = HMI_STATE_WAIT_CHECKSUM;  // 无数据，直接等待校验和
            }
        }
        break;
            
        case HMI_STATE_WAIT_DATA:
            if (hmi_parser.data_index < hmi_parser.data_len) {
                hmi_parser.data[hmi_parser.data_index++] = byte;
                hmi_parser.checksum ^= byte;  // 计算校验和
                
                if (hmi_parser.data_index >= hmi_parser.data_len) {
                    hmi_parser.state = HMI_STATE_WAIT_CHECKSUM;
                }
            } else {
                hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 数据溢出，重新开始
            }
            break;
            
        case HMI_STATE_WAIT_CHECKSUM:
            if (byte == hmi_parser.checksum) {
                hmi_parser.state = HMI_STATE_WAIT_TAIL1;
            } else {
                hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 校验和错误，重新开始
                // 可以添加错误处理，如发送NAK
                SendAck(hmi_parser.cmd_id, 0xFF);  // 发送校验和错误
            }
            break;
            
        case HMI_STATE_WAIT_TAIL1:
            if (byte == HMI_TAIL1) {
                hmi_parser.state = HMI_STATE_WAIT_TAIL2;
            } else {
                hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 帧尾1错误，重新开始
            }
            break;
            
        case HMI_STATE_WAIT_TAIL2:
            if (byte == HMI_TAIL2) {
                // 完整帧接收完成，处理命令
                ProcessFrame();
            }
            // 无论帧尾2是否正确，都回到初始状态
            hmi_parser.state = HMI_STATE_WAIT_HEADER1;
            break;
            
        default:
            hmi_parser.state = HMI_STATE_WAIT_HEADER1;  // 未知状态，重新开始
            break;
    }
}

/**
  * @brief  处理接收到的完整帧
  * @param  无
  * @retval 无
  */
static void ProcessFrame(void)
{
    uint8_t cmd_found = 0;
    
    // 查找命令处理函数
    for (uint16_t i = 0; i < hmi_cmd_table_size; i++) {
        if (hmi_cmd_table[i].cmd_id == hmi_parser.cmd_id) {
            // 调用命令处理函数
            if (hmi_cmd_table[i].handler != NULL) {
                hmi_cmd_table[i].handler(hmi_parser.data, hmi_parser.data_len);
            }
            cmd_found = 1;
            break;
        }
    }
    
    // 发送响应 (暂时禁用以解决中断阻塞问题)
    /*
    if (cmd_found) {
        SendAck(hmi_parser.cmd_id, 0x00);  // 命令处理成功
    } else {
        SendAck(hmi_parser.cmd_id, 0xFE);  // 未知命令
    }
    */
}

/**
  * @brief  发送确认响应
  * @param  cmd_id: 命令ID
  * @param  status: 状态码 (0x00=成功, 其他=错误码)
  * @retval 无
  */
static void SendAck(uint8_t cmd_id, uint8_t status)
{
    uint8_t ack_frame[8] = {
        HMI_HEADER1, HMI_HEADER2,  // 帧头
        0x80 | (cmd_id & 0x7F),     // 响应命令ID (最高位置1表示响应)
        0x01,                       // 数据长度 (1字节状态)
        status,                     // 状态码
        0x00,                       // 校验和 (临时值)
        HMI_TAIL1, HMI_TAIL2        // 帧尾
    };
    
    // 计算校验和 (从命令ID到数据结束)
    ack_frame[5] = CalculateChecksum(&ack_frame[2], 2);
    
    // 发送响应帧
    HAL_UART_Transmit(&huart1, ack_frame, sizeof(ack_frame), HAL_MAX_DELAY);
}

/**
  * @brief  计算校验和 (异或校验)
  * @param  data: 数据指针
  * @param  len: 数据长度
  * @retval 校验和
  */
static uint8_t CalculateChecksum(const uint8_t *data, uint16_t len)
{
    uint8_t checksum = 0;
    
    for (uint16_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    
    return checksum;
}


/**
  * @brief  发送响应帧
  * @param  cmd_id: 命令ID
  * @param  data: 响应数据指针
  * @param  len: 响应数据长度
  * @retval 无
  */
void HMI_SendResponse(uint8_t cmd_id, const uint8_t* data, uint16_t len)
{
    if (len > HMI_MAX_DATA_LEN) {
        return;  // 数据过长
    }
    
    uint8_t tx_buffer[8 + HMI_MAX_DATA_LEN];  // 帧头2 + 命令1 + 长度1 + 数据N + 校验1 + 帧尾2
    uint8_t *ptr = tx_buffer;
    uint8_t checksum = 0;
    
    // 帧头
    *ptr++ = HMI_HEADER1;
    *ptr++ = HMI_HEADER2;
    
    // 命令ID (最高位置0表示请求)
    *ptr = cmd_id & 0x7F;
    checksum ^= *ptr++;
    
    // 数据长度
    *ptr = (uint8_t)len;
    checksum ^= *ptr++;
    
    // 数据
    for (uint16_t i = 0; i < len; i++) {
        *ptr = data[i];
        checksum ^= *ptr++;
    }
    
    // 校验和
    *ptr++ = checksum;
    
    // 帧尾
    *ptr++ = HMI_TAIL1;
    *ptr++ = HMI_TAIL2;
    
    // 发送数据
    HAL_UART_Transmit(&huart1, tx_buffer, ptr - tx_buffer, HAL_MAX_DELAY);
}

/**
  * @brief  注册状态更新回调函数
  * @param  callback: 回调函数指针
  * @retval 无
  */
void HMI_Service_RegisterCallback(HMI_StateUpdateCallback_t callback)
{
    hmi_state_update_callback = callback;
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/

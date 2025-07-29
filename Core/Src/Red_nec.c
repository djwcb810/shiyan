/**********************************************************************************
 * @file    Red_nec.c
 * @brief   红外遥控(NEC协议)解码与处理模块
 *
 * --- 恢复功能简明指南 ---
 *
 * 1. **定义接口**:
 *    - 在 `Red_nec.h` 中添加查询函数声明: `uint8_t IR_Get_Key(void);` (0为无效键)。
 *
 * 2. **实现接口**:
 *    - 在 `Red_nec.c` 中定义一个静态全局变量 `g_ir_key` 用于存储新键值。
 *    - 修改 `hx1838_proc()`，使其在解码成功时更新 `g_ir_key`，而不是直接处理业务。
 *    - 实现 `IR_Get_Key()`，让它返回 `g_ir_key` 的值，并在返回后将其清零。
 *
 * 3. **恢复调用**:
 *    - 在 `main.c` 中，取消对 `Red_nec.h` 头文件、`hx1838_cap_start()` 初始化
 *      以及 `HX1838_demo()` 主循环调用的注释。
 *
 * 4. **编写逻辑**:
 *    - 在 `main.c` 的 `while(1)` 循环中，调用 `IR_Get_Key()` 获取键值。
 *    - 使用 `if` 或 `switch-case` 判断获取到的键值，并安全地修改 `g_hmi_states`
 *      中的状态变量，从而通过已有的HMI逻辑来间接控制灯效。
 *
 **********************************************************************************/

#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "string.h"
#include <stdlib.h> 
#include <math.h>
#include "stdio.h"
//#include "oled.h"  // 注释掉OLED头文件，当前项目没有此头文件
#include "usart.h"
#include "LightEffects.h"

// 外部变量声明已移除，改为通过接口交互
// extern ColorParam_t current_color;  // 已注释掉，解耦与主模块的依赖

#define  RX_DBG_EN   0

#define  RX_SEQ_NUM  33

#if RX_DBG_EN
#define RX_DBG(format, ...) printf(format, ##__VA_ARGS__)
#else
#define RX_DBG(format, ...) ;
#endif

static uint8_t  tim_udt_cnt      = 0;
static uint8_t  cap_pol          = 0; 
static uint8_t  cap_pulse_cnt    = 0;
static uint8_t  sta_idle         = 1;
static uint8_t  cap_frame        = 0;

static uint16_t rx_frame[RX_SEQ_NUM*2] = {0}; 

struct {
    uint16_t  src_data[RX_SEQ_NUM*2];
    uint16_t  repet_cnt;
    union{
        uint32_t rev;
        struct
        {
            uint32_t key_val_n:8;
            uint32_t key_val  :8;
            uint32_t addr_n   :8;
            uint32_t addr     :8;
        }_rev;
    }data;
}rx;

uint8_t appro(int num1,int num2)
{
    return (abs(num1-num2) < 300);
}

void rx_rcv_init(void)
{
    cap_frame     = 0;                                       //δ����������
    sta_idle      = 0;                                       //�ǿ���״̬
    tim_udt_cnt   = 0;                                       //��ʱ�������0
    cap_pulse_cnt = 0;                                       //���񵽵ļ�����0
    
    memset(rx_frame,0x00,sizeof(rx_frame));
}

/* ����жϻص����� */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{   
	if(TIM4 == htim->Instance)
	{
        if(sta_idle)                                          //空闲状态，不做任何处理
        {
            return;
        }
        
        tim_udt_cnt++;                                         //计数加一
        if(tim_udt_cnt == 3)                                   //计数3次
        {
            tim_udt_cnt = 0;                                   //计数清零
            sta_idle    = 1;                                   //设置为空闲状态
            cap_frame   = 1;                                   //标记捕获到新的数据
        }
	} 
}


/* ƽ�����жϻص� */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    static uint16_t tmp_cnt_l,tmp_cnt_h;
	if(TIM4 == htim->Instance)
	{
        switch(cap_pol)                                                                                         //根据捕获标志位判断是低电平还是高电平
        {   
            /* 捕获到低电平 */
            case 0:
                tmp_cnt_l = HAL_TIM_ReadCapturedValue(&htim4,TIM_CHANNEL_4);                                    //记录当前时间
                TIM_RESET_CAPTUREPOLARITY(&htim4, TIM_CHANNEL_4);                                               //复位极性
                TIM_SET_CAPTUREPOLARITY(&htim4, TIM_CHANNEL_4, TIM_INPUTCHANNELPOLARITY_RISING);                //改变极性
                
                cap_pol = 1;                                                                                    //捕获标志位为高电平
                
                if(sta_idle)                                                                                    //如果当前为空闲状态，捕获到的时间为第一次低电平
                {
                    rx_rcv_init();
                    break;                                                                                      //退出
                }
                rx_frame[cap_pulse_cnt] = tim_udt_cnt * 10000 + tmp_cnt_l - tmp_cnt_h;                          //上一次捕获的时间差，记录值
                tim_udt_cnt = 0;                                                                                //计数清零
                RX_DBG("(%2d)%4d us:H\r\n",cap_pulse_cnt,rx_frame[cap_pulse_cnt]);                              //DBG打印捕获到的高电平时间
                cap_pulse_cnt++;                                                                                //计数++
                break;
            
            /* 捕获到高电平 */
            case 1:
                tmp_cnt_h = HAL_TIM_ReadCapturedValue(&htim4,TIM_CHANNEL_4);
                TIM_RESET_CAPTUREPOLARITY(&htim4, TIM_CHANNEL_4);               
                TIM_SET_CAPTUREPOLARITY(&htim4, TIM_CHANNEL_4, TIM_ICPOLARITY_FALLING);
                
                cap_pol = 0;   
                if(sta_idle)
                {
                    rx_rcv_init();
                    break;
                }
                rx_frame[cap_pulse_cnt] = tim_udt_cnt * 10000 + tmp_cnt_h - tmp_cnt_l;
                tim_udt_cnt = 0;
                RX_DBG("(%2d)%4d us:L\r\n",cap_pulse_cnt,rx_frame[cap_pulse_cnt]);
                cap_pulse_cnt++;
                break;
            
            default:
                break;
        }
    }
}


/*************************************  API Layer **************************************************/
void hx1838_cap_start(void)
{
    HAL_TIM_Base_Start_IT(&htim4);
    HAL_TIM_IC_Start_IT(&htim4,TIM_CHANNEL_4);
}

uint8_t hx1838_data_decode(void)
{
    memcpy(rx.src_data,rx_frame,RX_SEQ_NUM*4);
    memset(rx_frame,0x00,RX_SEQ_NUM*4);   
    RX_DBG("========= rx.src[] =================\r\n");
    for(uint8_t i = 0;i<=(RX_SEQ_NUM*2);i++)
    {
        RX_DBG("[%d]%d\r\n",i,rx.src_data[i]);
    }
    RX_DBG("========= rx.rec =================\r\n");
    if(appro(rx.src_data[0],9000) && appro(rx.src_data[1],4500))                 //#1. ���ǰ����
    {
        uint8_t tmp_idx = 0;
        rx.repet_cnt  = 0;                                                       //�����ظ�������0
        for(uint8_t i = 2;i<(RX_SEQ_NUM*2);i++)                                  //#2. �������
        {
            if(!appro(rx.src_data[i],560))
            {
                RX_DBG("%d,err:%d != 560\r\n",i,rx.src_data[i]);
                return 0;
            }
            i++;
            if(appro(rx.src_data[i],1680))
            {
                rx.data.rev |= (0x80000000 >> tmp_idx);                          //�� tmp_idx Ϊ��1
                tmp_idx++;
            }
            else if(appro(rx.src_data[i],560))
            {
                rx.data.rev &= ~(0x80000000 >> tmp_idx);                         //�� tmp_idx λ��0
                tmp_idx++;
            }
            else
            {
                RX_DBG("%d,err:%d != 560||1680\r\n",i,rx.src_data[i+1]);
                return 0;
            }
        }
    }
    else if(appro(rx.src_data[0],9000) && appro(rx.src_data[1],2250) && appro(rx.src_data[2],560))
    {
        rx.repet_cnt++;
        return 2;
    }
    else
    {
        RX_DBG("ǰ���������\r\n");
        return 0;
    }
    return 1;
}

void hx1838_proc(uint8_t res)
{
    if(res == 0)
    {    
        return;
    }
    
    if(res == 2)
    {   
        return;
    }      
    /* 注释掉与主模块的耦合代码，改为通过接口交互
    switch(rx.data._rev.key_val)
    {
        case 162:
            // 按键1 - 红色
            current_color.r = 255; current_color.g = 0; current_color.b = 0;
            printf("按键1: 红色\r\n");
            break;
        
        case 98:
            // 按键2 - 绿色
            current_color.r = 0; current_color.g = 255; current_color.b = 0;
            printf("按键2: 绿色\r\n");
            break;
        
        case 226:
            // 按键3 - 白色
            current_color.r = 255; current_color.g = 255; current_color.b = 255;
            printf("按键3: 白色\r\n");
            break;
        
        default:
            printf("未知按键: %d\r\n", rx.data._rev.key_val);
            break;
    }
    */
}

void HX1838_demo(void)
{
    // 去掉无限循环，只处理一次数据就返回
    if(cap_frame)//标记捕获到新的数据
    {   
        uint8_t decode_result = hx1838_data_decode();
        
        // 输出解码结果
        if(decode_result == 1) {
            printf("\r\n成功接收到红外信号\r\n");
            printf("地址: 0x%02X\r\n", rx.data._rev.addr);
            printf("命令: 0x%02X\r\n", rx.data._rev.key_val);
        } else if(decode_result == 2) {
            printf("接收到重复码\r\n");
        } else {
            printf("解码失败\r\n");
        }
        
        hx1838_proc(decode_result);//处理数据
        cap_frame = 0;
    }
}


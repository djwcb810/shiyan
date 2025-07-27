#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "string.h"
#include <stdlib.h> 
#include <math.h>
#include "stdio.h"
#include "oled.h"
#include "usart.h"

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
	if(TIM1 == htim->Instance)
	{
        if(sta_idle)                                          //����״̬�������κδ���
        {
            return;
        }
        
        tim_udt_cnt++;                                         //���һ��
        if(tim_udt_cnt == 3)                                   //���3��
        {
            tim_udt_cnt = 0;                                   //�����������
            sta_idle    = 1;                                   //����Ϊ����״̬
            cap_frame   = 1;                                   //��ǲ����µ�����
        }
	} 
}


/* ��ƽ�����жϻص� */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    static uint16_t tmp_cnt_l,tmp_cnt_h;
	if(TIM1 == htim->Instance)
	{
        switch(cap_pol)                                                                                         //���ݼ��Ա�־λ�жϲ����ǵ͵�ƽ���Ǹߵ�ƽ
        {   
            /* �����½��� */
            case 0:
                tmp_cnt_l = HAL_TIM_ReadCapturedValue(&htim1,TIM_CHANNEL_1);                                    //��¼��ǰʱ��
                TIM_RESET_CAPTUREPOLARITY(&htim1, TIM_CHANNEL_1);                                               //��λ��������
                TIM_SET_CAPTUREPOLARITY(&htim1, TIM_CHANNEL_1, TIM_INPUTCHANNELPOLARITY_RISING);                //�ı伫��
                
                cap_pol = 1;                                                                                    //���Ա�־λ��Ϊ������
                
                if(sta_idle)                                                                                    //�����ǰΪ����״̬�����в��񵽵�ʱ��Ϊ��һ���½���
                {
                    rx_rcv_init();
                    break;                                                                                      //����
                }
                rx_frame[cap_pulse_cnt] = tim_udt_cnt * 10000 + tmp_cnt_l - tmp_cnt_h;                          //���ϴβ���ļ�ʱ�����¼ֵ
                tim_udt_cnt = 0;                                                                                //���������0
                RX_DBG("(%2d)%4d us:H\r\n",cap_pulse_cnt,rx_frame[cap_pulse_cnt]);                              //DBG����ӡ���񵽵ĵ�ƽ����ʱ��
                cap_pulse_cnt++;                                                                                //����++
                break;
            
            /* ���������� */
            case 1:
                tmp_cnt_h = HAL_TIM_ReadCapturedValue(&htim1,TIM_CHANNEL_1);
                TIM_RESET_CAPTUREPOLARITY(&htim1, TIM_CHANNEL_1);               
                TIM_SET_CAPTUREPOLARITY(&htim1, TIM_CHANNEL_1, TIM_ICPOLARITY_FALLING);
                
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
    HAL_TIM_Base_Start_IT(&htim1);
    HAL_TIM_IC_Start_IT(&htim1,TIM_CHANNEL_1);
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
    switch(rx.data._rev.key_val)
    {
        case 162:
            OLED_ShowNum(48,6,1,3,16);//显示1
            printf("按键值: 1\r\n");
            break;
        
        case 98:
            OLED_ShowNum(48,6,2,3,16);//显示2
            printf("按键值: 2\r\n");
            break;
        
        case 226:
            OLED_ShowNum(48,6,3,3,16);//显示3
            printf("按键值: 3\r\n");
            break;
        
        case 34:
            OLED_ShowNum(48,6,4,3,16);//显示4
            printf("按键值: 4\r\n");
            break;
        
        case 2:
            OLED_ShowNum(48,6,5,3,16);//显示5
            printf("按键值: 5\r\n");
            break;
        
        case 194:
            OLED_ShowNum(48,6,6,3,16);//显示6
            printf("按键值: 6\r\n");
            break;
        
        case 224:
            OLED_ShowNum(48,6,7,3,16);//显示7
            printf("按键值: 7\r\n");
            break;
        
        case 168:
            OLED_ShowNum(48,6,8,3,16);//显示8
            printf("按键值: 8\r\n");
            break;
        
        case 144:
            OLED_ShowNum(48,6,9,3,16);//显示9
            printf("按键值: 9\r\n");
            break;
        
        case 152:
            OLED_ShowNum(48,6,0,3,16);//显示0
            printf("按键值: 0\r\n");
            break;
        
        case 104:
            OLED_ShowChar(48,6,'*');//显示ASCII字符
            printf("按键值: *\r\n");
            break;
        
        case 176:
            OLED_ShowChar(48,6,'#');//显示ASCII字符
            printf("按键值: #\r\n");
            break;
                
        case 24:
            OLED_ShowChar(48,6,'^');//显示ASCII字符
            printf("按键值: ^\r\n");
            break;
                
        case 16:
            OLED_ShowChar(48,6,'<');//显示ASCII字符
            printf("按键值: <\r\n");
            break;
        
        case 74:
            OLED_ShowChar(48,6,'v');//显示ASCII字符
            printf("按键值: v\r\n");
            break;
        
        case 90:
            OLED_ShowChar(48,6,'>');//显示ASCII字符
            printf("按键值: >\r\n");
            break;
        
        case 56:
            OLED_ShowString(48,6,"OK");
            printf("按键值: OK\r\n");
            break;
        
        default:
            
            break;
        
    }
}

void HX1838_demo(void)
{
    printf("\r\n红外遥控接收程序启动\r\n");
    printf("等待接收红外信号...\r\n");
    
    hx1838_cap_start();//启动定时器1通道1输入捕获
    while(1)
    {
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
    
}


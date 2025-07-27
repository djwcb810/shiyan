#ifndef __RED_H
#define __RED_H 
#include "stm32f10x.h"
/*****************红外遥控******************
											STM32
 * 文件			:	红外遥控实现                   
 * 版本			: V1.0
 * 日期			: 2024.8.12
 * MCU			:	STM32F103C8T6
 * 接口			:	红外接收							
 * BILIBILI	:	红外遥控
 * 作者			:	红外遥控_实现

**********************BEGIN***********************/ 

// 位带操作宏定义，用于直接读取PB9
#define BITBAND(addr, bitnum) ((addr & 0xF0000000)+0x2000000+((addr &0xFFFFF)<<5)+(bitnum<<2)) 
#define MEM_ADDR(addr)  *((volatile unsigned long  *)(addr)) 
#define BIT_ADDR(addr, bitnum)   MEM_ADDR(BITBAND(addr, bitnum)) 
#define GPIOB_IDR_Addr    (GPIOB_BASE+8) //0x40010C08 
#define PBin(n)    BIT_ADDR(GPIOB_IDR_Addr,n)  //输入

#define RDATA 	PBin(9)	 	//红外接收数据

//红外遥控识别码(ID),每款遥控器的这个值都不一样,这里也有一个.
//我们选用的遥控器识别码为0
#define REMOTE_ID 0   

#define		Remote_GPIO_PORTGPIO_CLK								RCC_APB2Periph_GPIOB
#define		Remote_TIM_PORTGPIO_CLK								RCC_APB1Periph_TIM4
#define 	Remote_GPIO_PORT							GPIOB
#define 	Remote_GPIO_PIN								GPIO_Pin_9
#define 	Remote_TIM							TIM4
#define 	Remote_TIM_Channel							TIM_Channel_4
#define 	Remote_TIM_IT            TIM_IT_CC4

extern u8 RmtCnt;			//按键按下的次数
void Remote_Init(void);    	//红外接收头引脚初始化
u8 Remote_Scan(void);	    
#endif
















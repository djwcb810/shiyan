#include "stm32f10x.h"

/**
  * @brief  IO口初始化为输出模式
  * @param  GPIOx,Pin 目标IO口
  * @retval 无
  */
void IO_OutInit(GPIO_TypeDef* GPIOx,uint16_t Pin)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin= Pin;
    GPIO_InitStructure.GPIO_Mode= GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed= GPIO_Speed_50MHz;
	GPIO_Init(GPIOx, &GPIO_InitStructure);
}

/**
  * @brief  IO口输出状态
  * @param  GPIOx,Pin 目标IO口
  * @param  PinState IO口状态，0为低电平，非0为高电平
  * @retval 无
  */
void IO_OutPut(GPIO_TypeDef* GPIOx,uint16_t Pin,uint8_t PinState)
{
	if(PinState)
	{
		GPIO_SetBits(GPIOx,Pin);
	}
	else
	{
		GPIO_ResetBits(GPIOx,Pin);
	}
}

/**
  * @brief  IO口状态翻转
  * @param  GPIOx,Pin 目标IO口
  * @retval 无
  */
void IO_OutTurn(GPIO_TypeDef* GPIOx,uint16_t Pin)
{
	if(GPIO_ReadOutputDataBit(GPIOx,Pin))
	{
		GPIO_ResetBits(GPIOx,Pin);
	}
	else
	{
		GPIO_SetBits(GPIOx,Pin);
	}
}

/**
  * @brief  IO口初始化为输入模式
  * @param  GPIOx,Pin 目标IO口
  * @retval 无
  */
void IO_InInit(GPIO_TypeDef* GPIOx,uint16_t Pin)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin= Pin;
    GPIO_InitStructure.GPIO_Mode= GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed= GPIO_Speed_50MHz;
	GPIO_Init(GPIOx, &GPIO_InitStructure);
}

/**
  * @brief  IO口状态获取
  * @param  GPIOx,Pin 目标IO口
  * @retval IO口的状态，低电平为0，高电平为1
  */
uint8_t IO_InGet(GPIO_TypeDef* GPIOx,uint16_t Pin)
{
	return GPIO_ReadInputDataBit(GPIOx,Pin);
}

// =============================
// TIM1输入捕获初始化（用于红外遥控输入，PA8）
// =============================
void IR_TIM1_InputCapture_Init(void)
{
    // 1. 使能时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1 | RCC_APB2Periph_GPIOA, ENABLE);

    // 2. 配置PA8为浮空输入
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 3. TIM1输入捕获配置
    TIM_ICInitTypeDef TIM_ICInitStructure;
    TIM_ICInitStructure.TIM_Channel = TIM_Channel_1;
    TIM_ICInitStructure.TIM_ICPolarity = TIM_ICPolarity_Falling;
    TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI;
    TIM_ICInitStructure.TIM_ICPrescaler = TIM_ICPSC_DIV1;
    TIM_ICInitStructure.TIM_ICFilter = 0x0F;
    TIM_ICInit(TIM1, &TIM_ICInitStructure);

    // 4. 暂时禁用中断，只测试TIM1配置
    // TIM_ITConfig(TIM1, TIM_IT_Update, ENABLE);  // 启用更新中断
    // NVIC_InitTypeDef NVIC_InitStructure;
    // NVIC_InitStructure.NVIC_IRQChannel = TIM1_UP_IRQn;
    // NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 15;  // 最低优先级
    // NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    // NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    // NVIC_Init(&NVIC_InitStructure);

    // 5. 启动定时器
    TIM_Cmd(TIM1, ENABLE);
}


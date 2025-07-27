============================
红外遥控移植与集成方案（WS2812B主工程）
============================

一、移植目标
-------------
将"外部文件/18.红外遥控接收"项目中的红外解码功能移植到主工程，实现用红外遥控器按键（如OK键或1号键）控制灯效，功能等同于实体按键。

二、移植步骤
-------------
1. 复制红外解码核心代码
   - 将Red_nec.c、Red_nec.h（如有）复制到主工程Hardware/或新建IR/目录。
   - 复制或参考红外项目tim相关初始化代码，适配为标准库风格。

2. TIM1输入捕获初始化（以PA8为例）
   - 在主工程初始化中添加TIM1_CH1输入捕获模式配置，开启中断。
   - 参考如下标准库初始化模板：

```c
// RCC时钟使能
RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1 | RCC_APB2Periph_GPIOA, ENABLE);
// 配置PA8为浮空输入
GPIO_InitTypeDef GPIO_InitStructure;
GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8;
GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
GPIO_Init(GPIOA, &GPIO_InitStructure);
// TIM1输入捕获配置
TIM_ICInitTypeDef TIM_ICInitStructure;
TIM_ICInitStructure.TIM_Channel = TIM_Channel_1;
TIM_ICInitStructure.TIM_ICPolarity = TIM_ICPolarity_Falling;
TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI;
TIM_ICInitStructure.TIM_ICPrescaler = TIM_ICPSC_DIV1;
TIM_ICInitStructure.TIM_ICFilter = 0x0F;
TIM_ICInit(TIM1, &TIM_ICInitStructure);
// 使能中断
TIM_ITConfig(TIM1, TIM_IT_Update | TIM_IT_CC1, ENABLE);
NVIC_InitTypeDef NVIC_InitStructure;
NVIC_InitStructure.NVIC_IRQChannel = TIM1_CC_IRQn;
NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
NVIC_Init(&NVIC_InitStructure);
// 启动定时器
TIM_Cmd(TIM1, ENABLE);
```

3. 中断服务函数集成
   - 在stm32f10x_it.c中添加TIM1_CC_IRQHandler：

```c
void TIM1_CC_IRQHandler(void)
{
    if(TIM_GetITStatus(TIM1, TIM_IT_CC1) != RESET)
    {
        // 红外解码处理代码
        // 参考Red_nec.c中的中断处理逻辑
        TIM_ClearITPendingBit(TIM1, TIM_IT_CC1);
    }
}
```

4. 按键映射与灯效控制
   - 在红外解码成功后，根据按键码调用相应的灯效控制函数
   - 例如：OK键（0x15）或1号键（0x16）触发颜色切换

5. 测试与调试
   - 编译下载后，用红外遥控器测试按键响应
   - 确保灯效切换正常，无冲突

三、注意事项
-------------
1. 确保TIM1与现有定时器不冲突
2. 红外接收头正确连接到PA8
3. 遥控器电池电量充足
4. 解码成功后及时清除中断标志


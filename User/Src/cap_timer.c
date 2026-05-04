#include "stm32f4xx.h"                  // Device header

#include "cap_timer.h"
#include "usart.h"
#include "led.h"

#include "ADS8688.h"
/*
tim5 -- 1MHz

*/
TIM_ICInitTypeDef  TIM5_ICInitStructure;



void TIM7_Int_Init(u16 arr,u16 psc)
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM7,ENABLE);  ///使能TIM3时钟
	
  TIM_TimeBaseInitStructure.TIM_Period = arr; 	//自动重装载值
	TIM_TimeBaseInitStructure.TIM_Prescaler=psc;  //定时器分频
	TIM_TimeBaseInitStructure.TIM_CounterMode=TIM_CounterMode_Up; //向上计数模式
	TIM_TimeBaseInitStructure.TIM_ClockDivision=TIM_CKD_DIV1; 
	
	TIM_TimeBaseInit(TIM7,&TIM_TimeBaseInitStructure);//初始化TIM3
	
	TIM_ITConfig(TIM7,TIM_IT_Update,ENABLE); //允许定时器3更新中断
	TIM_Cmd(TIM7,ENABLE); //使能定时器3
	
	NVIC_InitStructure.NVIC_IRQChannel=TIM7_IRQn; //定时器3中断
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=0x01; //抢占优先级1
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=0x03; //子优先级3
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;
	NVIC_Init(&NVIC_InitStructure);
	
}

//定时器7中断服务函数

u32 TIM7_LastCnt;
u32 TIM_ExtCntFreq;
extern	u8 flag_90[2];
u8 flag_led=0;
extern u8 flag_200ms;

uint16_t v_suoxiang[2];
void TIM7_IRQHandler(void)
{
	if(TIM_GetITStatus(TIM7,TIM_IT_Update)==SET) //溢出中断
	{
		LED0=!LED0;//D2翻转
		if(flag_200ms==0)
		{
			flag_200ms=1;
				if(flag_90[0]==1 && flag_90[1]==1)
					Get_AUTO_RST_Mode_Data(v_suoxiang,2);		
		}
		
	}
	TIM_ClearITPendingBit(TIM7,TIM_IT_Update);  //清除中断标志位
}




void TIM4_Cnt_Init(void)
{
     

	GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4,ENABLE);  // 使能TIM4时钟
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);  // 使能GPIOEE

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;  // PE0
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;  // 浮空输入
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;  // 上拉
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
	GPIO_Init(GPIOE,&GPIO_InitStructure);

	GPIO_PinAFConfig(GPIOE, GPIO_PinSource0, GPIO_AF_TIM4);  // 复用TIM4

	TIM_TimeBaseStructure.TIM_Period = 0xFFFFFFFF;  // 重装值
	TIM_TimeBaseStructure.TIM_Prescaler = 10-1;   // 分频系数0
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1; 
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;  // 向上计数
	TIM_TimeBaseInit(TIM4, &TIM_TimeBaseStructure);

	TIM_ETRClockMode2Config(TIM4, TIM_ExtTRGPSC_OFF, TIM_ExtTRGPolarity_NonInverted, 0);  //外部时钟源模式2
	TIM_SetCounter(TIM4, 0);
	TIM_ITConfig(TIM4,TIM_IT_Update,ENABLE);
	//TIM_Cmd(TIM4, ENABLE);
}






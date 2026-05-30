/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "adc.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "arm_math.h"
#include "math.h"
#include "arm_const_structs.h"
#include "calculate.h"
#include "windowfunction.h"
#include "pid_phase.h"
#include "ADS8688.h"
#include "AD9833.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/*Start··········FFT变量·············*/

#define FFT_LENGTH		1024 		//FFT长度，默认是1024点FFT
#define ADC_SAMPLING_NUM 1024

uint16_t ADC1_value[1024];

float fft_inputbuf1[FFT_LENGTH*2];	//FFT输入数组 每个点两个float存实部 虚部
//float fft_outputbuf1[FFT_LENGTH];	//FFT输出数组

//static float Synthetic_WaveBuf[1024];
float Amplitude_Data1[ADC_SAMPLING_NUM / 2]; // 各个频率分量幅值(FFT后)

//u16 Fx_Vpp[5] = {0};    // 幅值
//extern u16 g_Wave1[128];
/*End··········FFT变量··············*/
uint8_t ua=2; //串口printf重定向，默认USART2
uint8_t flag3=0;//完成一次波形解析，系统开始持续调整 A′、B′
extern volatile uint8_t key;//按键命令触发变量
extern uint8_t wave_flag;//DDS:0A 1B

/*波形信息*/
/*分解的波形信息 0A 1B*/
uint16_t Wave_Type[2];//0:正弦 1：三角
uint32_t Basic_Freq[2];//识别出的真正频率
//double real_freq[2];//真正频率
uint32_t  real_freq_word[4];//真正频率控制字 用于设置AD9833 0为A低 2为A高 1为B低 3为B高
int delay_flag[2];//范围0~16，0为频率字不变，16为频率字加减1

/*······相位········*/
//screen_fi 为0-72的数，对应0-360的1/5
uint16_t screen_fi=0;//18对应90°
float fi_temp=0;
float channel2_fi=0;
uint8_t	flag_phase=0;//是否通过串口屏设置了相位差

extern uint32_t ch0_freqword;
extern uint32_t ch1_freqword;
extern uint8_t force;
//force=0 写频率
//force=1 写频率字

#define step_beishu 4
uint8_t flag_90[2]={0};
uint8_t flag_200ms=0;//每200ms一次调整 由TIM7置1
extern	uint16_t v_suoxiang[2];//锁相检测模块采到的两个通道电压值
float final_v[2]={0};//上一次锁相检测电压，用于计算变化量

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief 重定向 _write 函数，实现 printf 输出到串口
 * @param file 文件描述符，通常忽略
 * @param ptr 要输出的数据指针
 * @param len 要输出的数据长度
 * @retval 成功发送的字节数
 */
int _write(int file, char *ptr, int len) 
{
    if (ua == 2) {
        HAL_UART_Transmit(&huart2, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    } else if (ua == 1) {
        HAL_UART_Transmit(&huart1, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    }
    return len;
}


char msg[50];
void lcd_adjust()
{
			// printf("plus.aph=127\xff\xff\xff");
			// printf("plus.aph=127\xff\xff\xff");
			if(Wave_Type[0]==0)
			{
				ua=1;
				printf("波形1是正弦波,");
				// printf("ch0_tri.aph=0\xff\xff\xff");
				// printf("ch0_sin.aph=127\xff\xff\xff");
				// printf("ch0_wave.txt=\"正弦波\"\xff\xff\xff");
			}
			else
			{
				ua=1;
				printf("波形1是三角波,");

				// printf("ch0_tri.aph=127\xff\xff\xff");
				// printf("ch0_sin.aph=0\xff\xff\xff");
				// printf("ch0_wave.txt=\"三角波\"\xff\xff\xff");
			
			}
			printf("频率:%.2f kHz\r\n", (float)(Basic_Freq[0]/1000.0));
			// printf("ch0_freq.txt=\"%.2fkHz\"\xff\xff\xff",(float)(Basic_Freq[0]/1000));
			
			if(Wave_Type[1]==0)
			{
				printf("波形2是正弦波,");
				// printf("ch1_tri.aph=0\xff\xff\xff");
				// printf("ch1_sin.aph=127\xff\xff\xff");		
				// printf("ch1_wave.txt=\"正弦波\"\xff\xff\xff");				
			}
			else
			{
				printf("波形2是三角波,");
				// printf("ch1_tri.aph=127\xff\xff\xff");
				// printf("ch1_sin.aph=0\xff\xff\xff");
				// printf("ch1_wave.txt=\"三角波\"\xff\xff\xff");
			}
			printf("频率:%.2f kHz\r\n", (float)(Basic_Freq[1]/1000.0));
			// printf("ch1_freq.txt=\"%.2fkHz\"\xff\xff\xff",(float)(Basic_Freq[1]/1000));

			// printf("message.txt=\"已获取频谱，可点击右方查看，正在复现波形...\"\xff\xff\xff");
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
    uint16_t i=0;
    uint8_t wave_A_exist=0;
    uint8_t wave_B_exist=0;

	//平均频率微调（如果真实频率落在两个频率字之间）
    uint8_t flag_all_times=0;
    uint8_t flag_A_now_times=0;
    uint8_t flag_B_now_times=0;

    uint8_t flag_no_adjust=0;//是否禁止自动调整（避免普通锁相调整干扰指定相位差控制）
    
    
    float Vot_new[2]={0};//当前测得的锁相输出电压
    float Vot_old[2]={0};//上一次测得的锁相输出电压
    float D_Vot[2]={0};//两次电压差

	float now_pha_B=0;//当前 B′ 设置相位
    float now_pha_A=0;//当前 A′ 设置相位
    float temp1=0;//临时电压变量

	//校正 DDS 频率字和延时计数
    uint8_t flag_90_0[2]={0};
    uint16_t A_reach_16 = 0;
    uint16_t B_reach_16 = 0;
    uint16_t A_reach_0 = 0;
    uint16_t B_reach_0 = 0;
    
    double freq_word=0;//计算出的理想DDS频率字
    uint8_t flag_A_toggle=0;//是否到了切换频率字的时刻
    uint8_t flag_B_toggle=0;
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
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM3_Init();
  MX_TIM7_Init();
  /* USER CODE BEGIN 2 */
	setvbuf(stdout, NULL, _IONBF, 0);//让printf()尽量立刻进入_write()发送。
	setvbuf(stderr, NULL, _IONBF, 0);

  TIM3_Config(100000);
  HAL_TIM_Base_Start_IT(&htim7);
  ads8688_set();
  AD9833_Init();

  HAL_GPIO_WritePin(LED0_GPIO_Port,LED0_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LED1_GPIO_Port,LED1_Pin, GPIO_PIN_SET);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    if(  (flag3==1) && (key==0) && (flag_no_adjust==0) )//完成一次波形解析，系统开始持续调整 A′、B′
	{
		HAL_GPIO_WritePin(LED0_GPIO_Port,LED0_Pin, GPIO_PIN_RESET);
		{
			force=1;//频率字模式
			/*··············DDS 频率字轮换···············*/
			{
				if(wave_A_exist==1)
				{
					if(flag_all_times==0)
						adjust_channel_freq(0,real_freq_word[0],Wave_Type[0]);
					if(flag_A_toggle==1)
					{
						adjust_channel_freq(0,real_freq_word[2],Wave_Type[0]);	
						flag_A_toggle=0;
					}//用两个相邻频率字模拟一个带小数的频率字
				}	
				if(wave_B_exist==1)
				{
					if(flag_all_times==0)
						adjust_channel_freq(1,real_freq_word[1],Wave_Type[1]);
					if(flag_B_toggle==1)
					{
						adjust_channel_freq(1,real_freq_word[3],Wave_Type[1]);	
							flag_B_toggle=0;
					}					
				}				
				
				flag_A_now_times--;
				flag_B_now_times--;
				flag_all_times++;
				if(flag_A_now_times==0)
					flag_A_toggle=1;
				if(flag_B_now_times==0)
					flag_B_toggle=1;
			}
			
			/*··············采样与反馈···············*/			
			if(flag_all_times==4*step_beishu)//每 16 个调整周期做一次完整检测
			{
				ADC_DMA_Trig( ADC1_DMA_Size); 		
				HAL_Delay(5);				
				/*·······每 200ms 做锁相反馈······*/	
				if(flag_200ms==1 )//
				{
					flag_200ms=0;
					
					/*···········A'·············*/	
					if(wave_A_exist==1)
					{
						temp1=((float)v_suoxiang[0]-32767.0f)/32767.0f*5120.0f;//把锁相 ADC 值转换成电压、
						printf("%.3f\r\n",temp1);
						D_Vot[0]=temp1-final_v[0];//计算差值
						final_v[0]=temp1;
						
						if(D_Vot[0]>8.0f)//锁相输出电压在上升
						{
							delay_flag[0]--;
							if(delay_flag[0]<0)//如果一直减到 0 以下，就说明需要调整频率字
							{
								delay_flag[0]=0;
								A_reach_0 ++;
								if(A_reach_0 >= 5)
								{
									real_freq_word[0]++;
									real_freq_word[2]++;
									A_reach_0 = 0;
									delay_flag[0] = 16;
								}
							}	
						}
						else //if(D_Vot[0]<8.0f)
						{
							A_reach_0 = 0;
						}		
						
						if(D_Vot[0]<-8.0f)//锁相输出电压在下降
						{
							delay_flag[0]++;
							if(delay_flag[0]>16)//如果一直加到 16 以上，就说明另一个方向偏了
							{
								delay_flag[0]=16;
								A_reach_16 ++;
								if(A_reach_16 >= 5)
								{
									real_freq_word[0]--;
									real_freq_word[2]--;
									A_reach_16 = 0;
									delay_flag[0] = 0;
								}
							}
						}
						else
						{
							A_reach_16 = 0;
						}
					}
				
					/*···········B'·············*/
					if(wave_B_exist==1)
					{
						temp1=((float)v_suoxiang[1]-32767.0f)/32767.0f*5120.0f;
						D_Vot[1]=temp1-final_v[1];
						final_v[1]=temp1;
						
						if(D_Vot[1]>8.0f)//线向上
						{
							delay_flag[1]--;
							if(delay_flag[1]<0)
							{
								delay_flag[1]=0;
								B_reach_0 ++;
								if(B_reach_0 >= 5)
								{
									real_freq_word[1]++;
									real_freq_word[3]++;
									B_reach_0 = 0;
									delay_flag[1] = 16;
								}
							}
						}
						else
						{
							B_reach_0 = 0;
						}		
							
						
						if(D_Vot[1]<-8.0f)
						{
							delay_flag[1]++;
							if(delay_flag[1]>16)
							{
								delay_flag[1]=16;
								B_reach_16 ++;
								if(B_reach_16 >= 5)
								{
									real_freq_word[1]--;
									real_freq_word[3]--;
									B_reach_16 = 0;
									delay_flag[1] = 0;
								}
							}
						}
						else
						{
							B_reach_16 = 0;
						}								
								
								
					}
//          		temp1=((float)v_suoxiang[1]-32767.0f)/32767.0f*5120.0f;
//					D_Vot[1]=temp1-final_v[1];
//					final_v[1]=temp1;
//					printf("message.txt=\"D_Vot0=%.3f,delay_flag[0]=%d,D_Vot1=%.3f,delay_flag[1]=%d,\"\xff\xff\xff",D_Vot[0],delay_flag[0],D_Vot[1],delay_flag[1]);
					//if(D_Vot[0]<-)
				}

        		/*·········清零轮次计数·········*/	
				{
					flag_A_now_times=delay_flag[0];
					flag_B_now_times=delay_flag[1];
					flag_A_toggle=0;
					flag_B_toggle=0;
					flag_all_times=0;
					//每一轮完整调整结束后，重新开始计数
				}
				
				// /*··········FFT 幅值检测·········*/
				// {
				// 	for(i=0;i<FFT_LENGTH;i++)
				// 	{
				// 		ADC1_value[i]=ADC1_ConvertedValue[i];
				// 	}
					
				// 	for(i=0;i<FFT_LENGTH;i++)//准备 FFT 输入数据
				// 	{
				// 			fft_inputbuf1[2*i] = ADC1_value[ i ];//实部为ADC采样值
				// 			fft_inputbuf1[2*i+1]=0;//虚部全部为0
				// 	}
					
				// 	//执行 FFT
				// 	arm_cfft_f32(&arm_cfft_sR_f32_len1024 , fft_inputbuf1 , 0 , 1);//做 1024 点复数 FFT
				// 	arm_cmplx_mag_f32(fft_inputbuf1,Amplitude_Data1,FFT_LENGTH/2);	//把 FFT 结果从复数变成幅值
					
				// 	if(Basic_Freq[0]>160000)
				// 	{
				// 		Basic_Freq[0]-=625;
				// 	}
				// 	if(Basic_Freq[1]>160000)
				// 	{
				// 		Basic_Freq[1]-=625;
				// 	}
					
				// 	//判断 A、B 对应频点的幅值是否足够
				// 	if(Amplitude_Data1[Basic_Freq[0]/625]<200000)
				// 	{
				// 		wave_flag=0;
				// 		AD9833_Reset();
				// 		wave_A_exist=0;//幅值小于阈值就认为不存在
				// 	}
				// 	else
				// 	{
				// 		if(wave_A_exist==0)//检测到 A 存在，则重新打开 A′ 输出
				// 		{
				// 			force=1;
				// 			adjust_channel_freq(0,real_freq_word[0],Wave_Type[0]);
				// 			wave_A_exist=1;
				// 			flag_90[0]=0;
				// 			flag_90_0[0]=0;
				// 			Vot_old[0] = 0;
				// 		}
				// 	}
					
				// 	if(Amplitude_Data1[Basic_Freq[1]/625]<200000)
				// 	{
				// 		wave_flag=1;
				// 		AD9833_Reset();
				// 		wave_B_exist=0;//幅值小于阈值就认为不存在
				// 	}
				// 	else
				// 	{
				// 		if(wave_B_exist==0)//检测到B存在，则重新打开B'输出
				// 		{
				// 			force=1;
				// 			adjust_channel_freq(1,real_freq_word[1],Wave_Type[1]);
				// 			wave_B_exist=1;
				// 			flag_90[1]=0;
				// 			flag_90_0[1]=0;
				// 			Vot_old[1] = 0;
				// 		}
				// 	}
					
				// 	if(Basic_Freq[0]>160000)
				// 	{
				// 		Basic_Freq[0]+=625;
				// 	}
				// 	if(Basic_Freq[1]>160000)
				// 	{
				// 		Basic_Freq[1]+=625;
				// 	}
				// }

        		/*········锁相初始相位扫描·······*/
				// {
				// 	//ua=1;	
				// 	if(flag_90[0]==0 || flag_90[1]==0)
				// 	{		
				// 		get_phaseV(Vot_new, 2, 3);//读取锁相检测电压
						
				// 		/*··············A'···············*/
				// 		if(flag_90_0[0]==1)
				// 		{
				// 			D_Vot[0]=Vot_new[0]-Vot_old[0];
				// 			if((D_Vot[0]<0) && (Vot_new[0]<1300.0f)	&& (Vot_new[0]>-1300.0f)	)
				// 			{
				// 				final_v[0]=Vot_new[0];
				// 				flag_90[0]=1;// A′相位初调完成
				// 				flag_90_0[0]=0;
				// 			}																
				// 		}
				// 		else if(Vot_new[0]>0)
				// 		{
				// 			flag_90_0[0]=1;
				// 		}
						
				// 		if(flag_90[0]==0)//还没找到
				// 		{
				// 			now_pha_A+=50; //每次给 A′ 相位加 50°，继续扫描
				// 			if(now_pha_A > 360)
				// 			{
				// 				now_pha_A-=360;
				// 			}
				// 			adjust_channel_phase(0,now_pha_A,Wave_Type[0]);
				// 		}
					
				// 		Vot_old[0]=Vot_new[0];									
					
				// 		/*··············B'···············*/
				// 		if(flag_90_0[1]==1)
				// 		{
				// 			D_Vot[1]=Vot_new[1]-Vot_old[1];
				// 			if((D_Vot[1]<0) && (Vot_new[1]<1300.0f)	&& (Vot_new[1]>-1300.0f)	)
				// 			{
				// 				final_v[1]=Vot_new[1];
				// 				flag_90[1]=1;
				// 				flag_90_0[1]=0;
				// 			}																
				// 		}
				// 		else if(Vot_new[1]>0)
				// 		{
				// 			flag_90_0[1]=1;
				// 		}
						
				// 		if(flag_90[1]==0)//还没找到
				// 		{
				// 			now_pha_B+=50;
				// 			if(now_pha_B > 360)
				// 			{
				// 				now_pha_B-=360;
				// 			}
				// 			adjust_channel_phase(1,now_pha_B,Wave_Type[1]);
				// 		}
						
				// 			Vot_old[1]=Vot_new[1];		
				// 	}
				// 	//ua=2;
				// }
      		}
			else
			{
				HAL_Delay(10);
			}
		}
	}

	if(key==3)//WKUP按键 输出测试
	{
		//测试功能：让第1路(B') DDS 输出 100 kHz 正弦波
//		ua=1;
//		printf("key_0 pressed!\r\n");
		force=1;
		adjust_channel_freq(1,2684355,0);
		key=0;
	}

	if(key==1)//K1按键 复位测试
	{
		//测试功能：复位B'通道
		wave_flag=1;
		AD9833_Reset();    

		key=0;
	}

	if(key==2)//K0按键	核心功能 采样+FFT+分离
	{
		HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET);//D2点亮
		//重新开始识别和锁相
		flag_90[0]=0;
		flag_90[1]=0;
		flag_90_0[0]=0;
		flag_90_0[1]=0;
		flag_no_adjust=0;
		now_pha_A = 0;
		now_pha_B = 0;
		Vot_old[0] = 0;
		Vot_old[1] = 0;
		
		//清除频率校正边界计数
		A_reach_16 = 0;
		B_reach_16 = 0;
		A_reach_0 = 0;
		B_reach_0 = 0;
		
		key=0;

		// ua=2;
		printf("正在采样并解析波形...\r\n");
		// printf("message.txt=\"正在解析波形...\"\xff\xff\xff");

		adjust(10000);
		ADC_DMA_Trig( ADC1_DMA_Size); //启动 ADC DMA 采样	
		HAL_Delay(30);
		for(i=0;i<FFT_LENGTH;i++)
		{
			ADC1_value[i]=ADC1_ConvertedValue[i];
		}
		
		/*············FFT············*/
		for(i=0;i<FFT_LENGTH;i++)//准备FFT
		{
			fft_inputbuf1[2*i] = ADC1_value[ i ];//实部为ADC采样值
			fft_inputbuf1[2*i+1]=0;//虚部全部为0
		}	

		arm_cfft_f32(&arm_cfft_sR_f32_len1024 , fft_inputbuf1 , 0 , 1);//1024点FFT
		arm_cmplx_mag_f32(fft_inputbuf1,Amplitude_Data1,FFT_LENGTH/2);	//把运算结果求得幅值 
		
		Demultiplex(Amplitude_Data1, Wave_Type, Basic_Freq, FFT_LENGTH/2, 640000);//freq*64 //分离出两路信号信息
		// ua=2;
		lcd_adjust();

		/*·········按识别结果生成A'、B'········*/
		force=0;//频率模式
		adjust_channel_freq(0,(double)Basic_Freq[0],Wave_Type[0]);
		adjust_channel_freq(1,(double)Basic_Freq[1],Wave_Type[1]);
		adjust_channel_phase(0,0,Wave_Type[0]);//两路相位都设成 0
		adjust_channel_phase(1,0,Wave_Type[1]);
		now_pha_A=0;//软件记录相位和输出相位一致（零）
		now_pha_B=0;
		get_phaseV(Vot_old, 2, 3);//读取2个自动扫描通道，连续读3次，最后取平均。
		
		/*···········波形调整·············*/
		//A
		freq_word=2684355.0f/100000.0f*Basic_Freq[0];
		real_freq_word[0]=(int)(freq_word);//向下取整
		real_freq_word[2]=real_freq_word[0]+1; //较高的频率字
		// real_freq_word[0]=(int)(freq_word+0.1);//较低的频率字
		// real_freq_word[2]=real_freq_word[0]+1; //较高的频率字
		
		delay_flag[0]=4-(int)(	(freq_word-real_freq_word[0])/0.25f+0.5f	)	;//控制频率字切换的节奏
		delay_flag[0]*=step_beishu;				
		//B
		freq_word=2684355.0f/100000.0f*Basic_Freq[1];
		real_freq_word[1]=(int)(freq_word);//较低的频率字
		real_freq_word[3]=real_freq_word[1]+1; //较高的频率字
		// real_freq_word[1]=(int)(freq_word+0.1);
		// real_freq_word[3]=real_freq_word[1]+1;		
		
		delay_flag[1]=4-(int)(	(freq_word-real_freq_word[1])/0.25f+0.5f	)	;		
		delay_flag[1]*=step_beishu;

		/*············复位·············*/
		flag_A_now_times=delay_flag[0];
		flag_B_now_times=delay_flag[1];
		flag_all_times=0;

		// real_freq_word[0]=Basic_Freq[0];
		// real_freq_word[1]=Basic_Freq[1];
//		ua=2;
		printf("A频率字为：%ld和%ld  B频率字为：%ld和%ld \r\n",real_freq_word[0],real_freq_word[2],real_freq_word[1],real_freq_word[3]);
		printf("A延时数为：%d  B延时数为：%d \r\n",delay_flag[0],delay_flag[1]);
		//printf("message.txt=\" A'频率字为：%ld和%ld  B'频率字为：%ld和%ld \"\xff\xff\xff",real_freq_word[0],real_freq_word[2],real_freq_word[1],real_freq_word[3]);
		//printf("message.txt=\" A'延时数为：%d  B'延时数为：%d \"\xff\xff\xff",delay_flag[0],delay_flag[1]);			
		
		/*··········用户设置相位差控制···········*/	
// 		if(flag_phase==1)
// 		{
// 			flag_no_adjust=1;//停止普通自动调整
// 			force=0;
// //				adjust_channel_freq(0,Basic_Freq[0],0);
// //				real_freq_word[0]=real_freq_word[0];
// 			ch1_freqword=(uint32_t)(Basic_Freq[1]/Basic_Freq[0])*(uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f);
// 			real_freq_word[1]=ch1_freqword;
// 			//float t=(5.0f*(float)Basic_Freq[0]/(float)Basic_Freq[1]);
// 			//ua=1;
// 			//printf("t=%f，%d\r\n",t,screen_fi);
// //				fi_temp=-(float)screen_fi*t;
// //				if(fi_temp<0)
// //				{
// //					fi_temp=fi_temp+360.0f;				
// //				}
// 			//printf("fi_temp=%f，\r\n",fi_temp);
// 			force=1;
	
// 			wave_flag=1;
// 			AD9833_Reset();								
// 			wave_flag=0;
// 			AD9833_Reset();

// 			/*·········针对2、3、4、5倍频补偿·········*/
// 			if(Basic_Freq[1]/Basic_Freq[0]==2)
// 			{
// 				together_phase(0,(float)screen_fi*5.0f+1.0f);
// 				together_phase(0,(float)screen_fi*5.0f+1.0f);
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
			
// 			}
// 			else if(Basic_Freq[1]/Basic_Freq[0]==3)
// 			{
// 				together_phase(0,(float)screen_fi*5.0f+1.5f);
// 				together_phase(0,(float)screen_fi*5.0f+1.5f);
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
// 			}
// 			else if(Basic_Freq[1]/Basic_Freq[0]==4)	
// 			{
// 				together_phase(0,(float)screen_fi*5.0f+2.0f);
// 				together_phase(0,(float)screen_fi*5.0f+2.0f);
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
// 			}
// 			else if(Basic_Freq[1]/Basic_Freq[0]==5)	
// 			{
// 				together_phase(0,(float)screen_fi*5.0f+3.0f);
// 				together_phase(0,(float)screen_fi*5.0f+3.0f);
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
// 				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
// 			}
// //				together_phase(fi_temp,0);
// //				delay_us(10);		
// //				together_phase(fi_temp,0);
// 				// ua=2;
// 		}

		// ua=2;
		// printf("message.txt=\"分解完成！\"\xff\xff\xff");
		flag_phase=0;
		flag3=1;
		wave_A_exist=1;
		wave_B_exist=1;
		HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET);
	}
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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
#ifdef USE_FULL_ASSERT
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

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
#define TIM3_ADC_TRGO_PSC 0U
#define TIM3_ADC_TRGO_ARR 839U
#define AD630_WINDOW_SAMPLE_COUNT 16U
#define AD630_WINDOW_INTERVAL_MS 10U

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
uint16_t delay_flag[2];//范围0~16，0为立即切高频率字，16为整轮保持低频率字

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
#define DDS_DITHER_ROUND_SLOTS (4U * step_beishu)
#define DDS_DITHER_SLOT_MS AD630_WINDOW_INTERVAL_MS
volatile uint8_t flag_90[2]={0};//初始相位扫描是否完成
volatile uint8_t flag_200ms=0;//每200ms一次调整 由TIM7置1

/* ---- 串口屏接收（USART1）---- */
/* 逐字节接收，以 0xFF 0xFF 0xFF 为帧尾
 * RX_STA: bit15=帧接收完成  bit14=收到第二个0xFF  bit13=收到第一个0xFF
 *         bit12~0=已收到的有效字节数
 */
#define USART1_REC_LEN 32
uint8_t  USART1_RX_BUF[USART1_REC_LEN];
uint16_t USART1_RX_STA = 0;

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
		// p2=信号A, p3=信号B, pic ID 需 +1（ID 0 已被占用）
		// Wave_Type: 0=正弦, 1=三角
		ua = 1;
		printf("p2.pic=%d\xff\xff\xff", Wave_Type[0] + 1);
		printf("p3.pic=%d\xff\xff\xff", Wave_Type[1] + 1);
		ua = 2;
}

typedef struct {
    uint8_t *wave_A_exist;
    uint8_t *wave_B_exist;
    uint8_t *flag_all_times;
    int *flag_A_now_times;
    int *flag_B_now_times;
    uint8_t *flag_A_toggle;
    uint8_t *flag_B_toggle;
} FeedbackDdsContext;

static void Feedback_ResetDdsRound(FeedbackDdsContext *ctx)
{
    if (ctx == NULL) {
        return;
    }

    *(ctx->flag_A_now_times) = delay_flag[0];
    *(ctx->flag_B_now_times) = delay_flag[1];
    *(ctx->flag_A_toggle) = (delay_flag[0] == 0U) ? 1U : 0U;
    *(ctx->flag_B_toggle) = (delay_flag[1] == 0U) ? 1U : 0U;
    *(ctx->flag_all_times) = 0U;
}

static void Feedback_RunDdsSlot(void *context)
{
    FeedbackDdsContext *ctx = (FeedbackDdsContext *)context;

    if (ctx == NULL) {
        return;
    }

    force = 1U;

    if (*(ctx->wave_A_exist) == 1U) {
        if (*(ctx->flag_all_times) == 0U) {
            adjust_channel_freq(0, real_freq_word[0], Wave_Type[0]);
        }
        if (*(ctx->flag_A_toggle) == 1U) {
            adjust_channel_freq(0, real_freq_word[2], Wave_Type[0]);
            *(ctx->flag_A_toggle) = 0U;
        }
    }

    if (*(ctx->wave_B_exist) == 1U) {
        if (*(ctx->flag_all_times) == 0U) {
            adjust_channel_freq(1, real_freq_word[1], Wave_Type[1]);
        }
        if (*(ctx->flag_B_toggle) == 1U) {
            adjust_channel_freq(1, real_freq_word[3], Wave_Type[1]);
            *(ctx->flag_B_toggle) = 0U;
        }
    }

    if (*(ctx->flag_A_now_times) > 0) {
        (*(ctx->flag_A_now_times))--;
        if (*(ctx->flag_A_now_times) == 0) {
            *(ctx->flag_A_toggle) = 1U;
        }
    }

    if (*(ctx->flag_B_now_times) > 0) {
        (*(ctx->flag_B_now_times))--;
        if (*(ctx->flag_B_now_times) == 0) {
            *(ctx->flag_B_toggle) = 1U;
        }
    }

    if (*(ctx->flag_all_times) < DDS_DITHER_ROUND_SLOTS) {
        (*(ctx->flag_all_times))++;
    }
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
    int flag_A_now_times=0;
    int flag_B_now_times=0;

    uint8_t flag_no_adjust=0;//是否禁止自动调整（避免普通锁相调整干扰指定相位差控制）
    
	//校正 DDS 频率字和延时计数
    double freq_word=0;//计算出的理想DDS频率字
    uint8_t flag_A_toggle=0;//是否到了切换频率字的时刻
    uint8_t flag_B_toggle=0;
    ADS8688_Status_t ads_status = ADS8688_ERR_INIT;
    FeedbackDdsContext feedback_dds_ctx = {
        &wave_A_exist,
        &wave_B_exist,
        &flag_all_times,
        &flag_A_now_times,
        &flag_B_now_times,
        &flag_A_toggle,
        &flag_B_toggle
    };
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
  
  ads_status = ads8688_set();
  AD9833_Init();
  HAL_TIM_Base_Start(&htim3);
  if (ads_status == ADS8688_OK)
  {
    HAL_TIM_Base_Start_IT(&htim7);
  }
  else
  {
    flag_no_adjust = 1;
    printf("ADS8688 init failed: %d\r\n", (int)ads_status);
    ua = 1;
    printf("message.txt=\"ADS8688 init failed:%d\"\xff\xff\xff", (int)ads_status);
    ua = 2;
  }

  HAL_GPIO_WritePin(LED0_GPIO_Port,LED0_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LED1_GPIO_Port,LED1_Pin, GPIO_PIN_SET);

  /* 开启 USART1 RXNE 中断，逐字节接收串口屏数据 */
  __HAL_UART_ENABLE_IT(&huart1, UART_IT_RXNE);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    ADS8688_Service();

    /* ---- 串口屏命令解析 ---- */
    if (USART1_RX_STA & 0x8000)
    {
        USART1_RX_STA = 0;
        /* 0x01 0x00 → 启动分离 */
        if (USART1_RX_BUF[0] == 0x01 && USART1_RX_BUF[1] == 0x00)
        {
            key = 2;
            flag3 = 0;
        }
        /* 0x02 xx → 设置相位差，xx 为 0-72 对应 0-360° */
        if (USART1_RX_BUF[0] == 0x02)
        {
            screen_fi = USART1_RX_BUF[1];
            flag_phase = 1;
            ua = 1;
            printf("message.txt=\"已设置相位差:%d°\"\xff\xff\xff", screen_fi * 5);
            ua = 2;
        }
    }

    if(  (flag3==1) && (key==0) && (flag_no_adjust==0) && (ads8688_fault == ADS8688_OK) )//完成一次波形解析，系统开始持续调整 A′、B′
	{
		HAL_GPIO_WritePin(LED0_GPIO_Port,LED0_Pin, GPIO_PIN_RESET);

        Feedback_RunDdsSlot(&feedback_dds_ctx);
        HAL_Delay(DDS_DITHER_SLOT_MS);

        /*··············采样与反馈···············*/
        if(flag_all_times >= DDS_DITHER_ROUND_SLOTS)//每 16 个调整周期做一次完整检测
        {
            Feedback_ResetDdsRound(&feedback_dds_ctx);

            /*·······每 200ms 做锁相反馈······*/
            if((flag_200ms==1) && (ads8688_fault == ADS8688_OK))
            {
                AD630LockMetric metric[2];

                __disable_irq();
                flag_200ms=0;
                ads8688_data_ready = 0U;
                __enable_irq();

                if (AD630_MeasureWindowServiced(metric,
                                                AD630_WINDOW_SAMPLE_COUNT,
                                                AD630_WINDOW_INTERVAL_MS,
                                                Feedback_RunDdsSlot,
                                                &feedback_dds_ctx) != 0U)
                {
                    ua = 2;
                    if(wave_A_exist==1)
                    {
                        (void)PLLPhase_UpdateWindow(0U, &metric[0], delay_flag, real_freq_word);
                    }
                    if(wave_B_exist==1)
                    {
                        (void)PLLPhase_UpdateWindow(1U, &metric[1], delay_flag, real_freq_word);
                    }
                }
                else
                {
                    printf("AD630 window sample unavailable\r\n");
                }

                Feedback_ResetDdsRound(&feedback_dds_ctx);
            }
        }
	}

	if(key==3)//WKUP按键 输出测试
	{
		//测试功能：让第1路(B') DDS 输出 100 kHz 正弦波
//		ua=1;
//		printf("key_0 pressed!\r\n");
		// force=1;
		// adjust_channel_freq(1,2684355,0);
		force = 1;
		adjust_channel_freq(0,1342178,0);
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
		flag_90[0]=1;
		flag_90[1]=1;
		flag_no_adjust=0;
		
		key=0;

		ua = 1;
		printf("message.txt=\"正在解析波形...\"\xff\xff\xff");

		adjust_adc_sample_freq(100000);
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
		
		/*···········波形调整·············*/
		//A
		freq_word=2684355.0f/100000.0f*Basic_Freq[0];
		real_freq_word[0]=(int)(freq_word);//向下取整
		real_freq_word[2]=real_freq_word[0]+1; //较高的频率字、
		delay_flag[0]=4-(int)(	(freq_word-real_freq_word[0])/0.25f+0.5f	)	;//控制频率字切换的节奏
		delay_flag[0]*=step_beishu;		

		//B
		freq_word=2684355.0f/100000.0f*Basic_Freq[1];
		real_freq_word[1]=(int)(freq_word);//较低的频率字
		real_freq_word[3]=real_freq_word[1]+1; //较高的频率字
		
		delay_flag[1]=4-(int)(	(freq_word-real_freq_word[1])/0.25f+0.5f	)	;		
		delay_flag[1]*=step_beishu;

		HAL_Delay(100);
		PLLPhase_ResetRuntime(delay_flag, real_freq_word);

		/*············复位·············*/
		Feedback_ResetDdsRound(&feedback_dds_ctx);

		/*··········用户设置相位差控制···········*/	
		if(flag_phase==1)
		{
			flag_no_adjust=1;//停止普通自动调整
			force=0;
//				adjust_channel_freq(0,Basic_Freq[0],0);
//				real_freq_word[0]=real_freq_word[0];
			ch1_freqword=(uint32_t)(Basic_Freq[1]/Basic_Freq[0])*(uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f);
			real_freq_word[1]=ch1_freqword;
			//float t=(5.0f*(float)Basic_Freq[0]/(float)Basic_Freq[1]);
			//ua=1;
			//printf("t=%f，%d\r\n",t,screen_fi);
//				fi_temp=-(float)screen_fi*t;
//				if(fi_temp<0)
//				{
//					fi_temp=fi_temp+360.0f;
//				}
			//printf("fi_temp=%f，\r\n",fi_temp);
			force=1;
	
			wave_flag=1;
			AD9833_Reset();
			wave_flag=0;
			AD9833_Reset();

			/*·········针对2、3、4、5倍频补偿·········*/
			if(Basic_Freq[1]/Basic_Freq[0]==2)
			{
				together_phase(0,(float)screen_fi*5.0f+1.0f);
				together_phase(0,(float)screen_fi*5.0f+1.0f);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
			
			}
			else if(Basic_Freq[1]/Basic_Freq[0]==3)
			{
				together_phase(0,(float)screen_fi*5.0f+1.5f);
				together_phase(0,(float)screen_fi*5.0f+1.5f);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
			}
			else if(Basic_Freq[1]/Basic_Freq[0]==4)
			{
				together_phase(0,(float)screen_fi*5.0f+2.0f);
				together_phase(0,(float)screen_fi*5.0f+2.0f);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
			}
			else if(Basic_Freq[1]/Basic_Freq[0]==5)
			{
				together_phase(0,(float)screen_fi*5.0f+3.0f);
				together_phase(0,(float)screen_fi*5.0f+3.0f);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
				together_freq((uint32_t)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);
			}
//				together_phase(fi_temp,0);
//				delay_us(10);
//				together_phase(fi_temp,0);
				// ua=2;
		}

		// 屏幕显示频率和完成状态
		ua = 1;
		printf("t0.txt=\"%.2fkHz\"\xff\xff\xff", (float)Basic_Freq[0] / 1000.0f);
		printf("t1.txt=\"%.2fkHz\"\xff\xff\xff", (float)Basic_Freq[1] / 1000.0f);
		printf("message.txt=\"分离完成\"\xff\xff\xff");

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

#include "stm32f4xx_hal.h"
#include "delay.h"
#include "usart.h"
#include "led.h"
#include "adc_dma_timer.h"
#include "key.h"
#include "timer.h" 
#include "exti.h"
#include "calculate.h"
#include "cap_timer.h"
#include "math.h" 
#include "arm_math.h"  
#include "arm_const_structs.h"
#include "windowfunction.h"
#include "pid_phase.h"
#include "ADS8688.h"
#include "adc.h"
#include "AD9833.h"

void lcd_adjust();
/*

PB1--FFT输入脚
PC9为两个dds的外部时钟，4MHz

*/


/*··········FFT变量·············*/

#define FFT_LENGTH		1024 		//FFT长度，默认是1024点FFT
#define ADC_SAMPLING_NUM 1024

u16 ADC1_value[1024];

float fft_inputbuf1[FFT_LENGTH*2];	//FFT输入数组
float fft_outputbuf1[FFT_LENGTH];	//FFT输出数组

//static float Synthetic_WaveBuf[1024];
float Amplitude_Data1[ADC_SAMPLING_NUM / 2]; // 各个频率分量幅值(FFT后)

//u16 Fx_Vpp[5] = {0};    // 幅值
//extern u16 g_Wave1[128];

/*··························*/
u8 ua=2;
u8 flag3=0;
extern char key;
extern u8 wave_flag;

/*波形信息*/
/*分解的波形信息*/
u16 Wave_Type[2];
u32 Basic_Freq[2];
double real_freq[2];//真正频率
//0 2 为A
//2 3 为B
u32 real_freq_word[4];//真正频率字
//0-A 1-B
int delay_flag[2];

/*······相位········*/
//screen_fi 为0-72的数，对应0-360的-2.5数
u16 screen_fi=0;//18--90°
float fi_temp=0;
float channel2_fi=0;

u8	flag_phase=0;	

extern u32 ch0_freqword;
extern u32 ch1_freqword;
extern u8 force;
//force=0 写频率
//force=1 写频率字


#define step_beishu 4

u8 flag_90[2]={0};
extern	uint16_t v_suoxiang[2];
float final_v[2]={0};
u8 flag_200ms=0;	


int main(void)
{  
	
	float t=0;
	u16 i=0;
	u8 wave_A_exist=0;
	u8 wave_B_exist=0;
	u8 flag_all_times=0;
	u8 flag_A_now_times=0;
	u8 flag_B_now_times=0;
	u8 flag_no_adjust=0;
	
	
	
	float Vot_new[2]={0};
	float Vot_old[2]={0};
	float now_pha_B=0;
	float now_pha_A=0;
	float D_Vot[2]={0};
	float temp1=0;
	u8 flag_90_0[2]={0};
	u16 A_reach_16 = 0;
	u16 B_reach_16 = 0;
	u16 A_reach_0 = 0;
	u16 B_reach_0 = 0;
	

	
	double freq_word=0;
	u8 flag_A_toggle=0;
	u8 flag_B_toggle=0;
	
//	{
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);//设置系统中断优先级分组2
	delay_init(168);  //初始化延时函数

	LED_Init();					//初始化LED
	//KEY_Init();					//初始化按键
	EXTIX_Init();
	TIM7_Int_Init(2000-1,8400-1);
	ADC_GPIO_Init();
	//TIM3_Config(SAM_FRE);
	ADC_Config();
	Adc_Init();
	uart_init(115200);		//初始化串口波特率为115200
	uart1_init(115200);

	ads8688_set();
	AD9833_Init();
//	}	
		
	ua=1;
	printf("welcome~\n");

//	adjust_channel_freq(0,50000,0);
//	adjust_channel_freq(1,100000,0);

ua=2;
		while(1) 
	{	
		
			/*··············串口屏幕···············*/
		if(USART_RX_STA&0x8000)
		{		
			USART_RX_STA=0;
			if(USART_RX_BUF[0]==0x01&&USART_RX_BUF[1]==0x00)
			{
					key=3;
					flag3=0;
			}
			if(USART_RX_BUF[0]==0x02)
			{
				screen_fi=USART_RX_BUF[1];
				flag_phase=1;
				printf("message.txt=\"设置相位差为:%d\"\xff\xff\xff",screen_fi*5);
			}
			if(USART_RX_BUF[0]==0x03&&USART_RX_BUF[1]==0x00)
			{		
				printf("cle draw.s1.id,0\xff\xff\xff");
				for(i=2;i<FFT_LENGTH/2;i+=2)//生成信号序列
					{
						
						printf("add draw.s1.id,0,%d\xff\xff\xff",(int)(Amplitude_Data1[i])/1900);
		//				printf("ADC1:%f\r\n",Amplitude_Data1[i]);
					}	
			}	
		}
		
		
		if(  (flag3==1) && (key==0) && (flag_no_adjust==0) )
		{
			force=1;	
			/*··············延时部分···············*/
			{
				if(wave_A_exist==1)
				{
					if(flag_all_times==0)
							adjust_channel_freq(0,real_freq_word[0],Wave_Type[0]);
					if(flag_A_toggle==1)
					{
							adjust_channel_freq(0,real_freq_word[2],Wave_Type[0]);	
							flag_A_toggle=0;
					}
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
			
			/*··············采点延时···············*/			


			
			if(flag_all_times==4*step_beishu)
			{
				ADC_DMA_Trig( ADC1_DMA_Size); 		
				delay_ms(5);				
				/*·············在此调整···············*/	
				if(flag_200ms==1 )
				{
					flag_200ms=0;
					
						/*···········A'·············*/	
					if(wave_A_exist==1)
					{
						temp1=((float)v_suoxiang[0]-32767.0f)/32767.0f*5120.0f;
						D_Vot[0]=temp1-final_v[0];
						final_v[0]=temp1;
						
						if(D_Vot[0]>8.0f)//线向上
						{
							delay_flag[0]--;
							if(delay_flag[0]<0)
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
						
						if(D_Vot[0]<-8.0f)
						{
							delay_flag[0]++;
							if(delay_flag[0]>16)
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
//					temp1=((float)v_suoxiang[1]-32767.0f)/32767.0f*5120.0f;
//					D_Vot[1]=temp1-final_v[1];
//					final_v[1]=temp1;
//					printf("message.txt=\"D_Vot0=%.3f,delay_flag[0]=%d,D_Vot1=%.3f,delay_flag[1]=%d,\"\xff\xff\xff",D_Vot[0],delay_flag[0],D_Vot[1],delay_flag[1]);
					//if(D_Vot[0]<-)
				}
				
				
				/*·············轮次清零···············*/	
				{
					flag_A_now_times=delay_flag[0];
					flag_B_now_times=delay_flag[1];
					flag_A_toggle=0;
					flag_B_toggle=0;
					flag_all_times=0;
				}
				
				/*·············判断幅值···············*/
				{
					for(i=0;i<1024;i++)
					{
						ADC1_value[i]=ADC1_ConvertedValue[i];
					}
					
					for(i=0;i<FFT_LENGTH;i++)//生成信号序列
					{
							fft_inputbuf1[2*i] = ADC1_value[ i ];//实部为ADC采样值
							fft_inputbuf1[2*i+1]=0;//虚部全部为0
					}	

					arm_cfft_f32(&arm_cfft_sR_f32_len1024 , fft_inputbuf1 , 0 , 1);
					arm_cmplx_mag_f32(fft_inputbuf1,Amplitude_Data1,FFT_LENGTH/2);	//把运算结果复数求模得幅值 
					
					if(Basic_Freq[0]>160000)
					{
						Basic_Freq[0]-=625;
					}
					if(Basic_Freq[1]>160000)
					{
						Basic_Freq[1]-=625;
					}
					
					if(Amplitude_Data1[Basic_Freq[0]/625]<200000)
					{
						wave_flag=0;
						AD9833_Reset();
						wave_A_exist=0;
					}
					else
					{
						if(wave_A_exist==0)
						{
							force=1;
							adjust_channel_freq(0,real_freq_word[0],Wave_Type[0]);
							wave_A_exist=1;
							flag_90[0]=0;
							flag_90_0[0]=0;
							Vot_old[0] = 0;
						}
					}
					
					if(Amplitude_Data1[Basic_Freq[1]/625]<200000)
					{
						wave_flag=1;
						AD9833_Reset();
						wave_B_exist=0;
					}
					else
					{
						if(wave_B_exist==0)
						{
							force=1;
							adjust_channel_freq(1,real_freq_word[1],Wave_Type[1]);
							wave_B_exist=1;
							flag_90[1]=0;
							flag_90_0[1]=0;
							Vot_old[1] = 0;
						}
					}
					
					if(Basic_Freq[0]>160000)
					{
						Basic_Freq[0]+=625;
					}
					if(Basic_Freq[1]>160000)
					{
						Basic_Freq[1]+=625;
					}
				}		
				
				/*·············规定相位···············*/
				{
												ua=1;	
												if(flag_90[0]==0 || flag_90[1]==0)
												{		
															get_phaseV(Vot_new, 2, 3);
													
												/*··············A'···············*/
															if(flag_90_0[0]==1)
															{
																	D_Vot[0]=Vot_new[0]-Vot_old[0];
																	if((D_Vot[0]<0) && (Vot_new[0]<1300.0f)	&& (Vot_new[0]>-1300.0f)	)
																	{
																		final_v[0]=Vot_new[0];
																		flag_90[0]=1;
																		flag_90_0[0]=0;
																	}																
															}
															else if(Vot_new[0]>0)
															{
																	flag_90_0[0]=1;
															}
																
															if(flag_90[0]==0)
														  {
																now_pha_A+=50;
																if(now_pha_A > 360)
																{
																	now_pha_A-=360;
																}
																adjust_channel_phase(0,now_pha_A,Wave_Type[0]);
															}
														
															Vot_old[0]=Vot_new[0];													
													
												/*··············B'···············*/
															if(flag_90_0[1]==1)
															{
																	D_Vot[1]=Vot_new[1]-Vot_old[1];
																	if((D_Vot[1]<0) && (Vot_new[1]<1300.0f)	&& (Vot_new[1]>-1300.0f)	)
																	{
																		final_v[1]=Vot_new[1];
																		flag_90[1]=1;
																		flag_90_0[1]=0;
																	}																
															}
															else if(Vot_new[1]>0)
															{
																	flag_90_0[1]=1;
															}
																
															if(flag_90[1]==0)
														  {
																now_pha_B+=50;
																if(now_pha_B > 360)
																{
																	now_pha_B-=360;
																}
																adjust_channel_phase(1,now_pha_B,Wave_Type[1]);
															}
														
															Vot_old[1]=Vot_new[1];		
												}
												ua=2;
												
												
				}										
			}
			else
			{
				delay_ms(10);
			}
			
				/*··············END················*/
		}
  
		
		
		if(key==1)	
		{
//			ua=1;
//			printf("key_0 pressed!\r\n");
			force=1;
			
			adjust_channel_freq(1,2684355,0);
			key=0;
		}
		
		if(key==2)
		{
//			ua=1;
//			printf("key_1 pressed!\r\n");

//			wave_flag=0;
//			AD9833_Reset();	
			wave_flag=1;
			AD9833_Reset();	

			key=0;
		}		
		
		if(key==3)	//采波形，fft
		{
			flag_90[0]=0;
			flag_90[1]=0;
			flag_90_0[0]=0;
			flag_90_0[1]=0;
			flag_no_adjust=0;
			now_pha_A = 0;
			now_pha_B = 0;
			Vot_old[0] = 0;
			Vot_old[1] = 0;
			
			A_reach_16 = 0;
			B_reach_16 = 0;
			A_reach_0 = 0;
			B_reach_0 = 0;
			
			{
					key=0;
					
//					ua=1;
//					printf("key_WKUP pressed!\r\n");
					ua=2;
					printf("message.txt=\"正在解析波形...\"\xff\xff\xff");
					adjust(10000);
						
					ADC_DMA_Trig( ADC1_DMA_Size); 		
					
					delay_ms(30);
					for(i=0;i<1024;i++)
					{
						ADC1_value[i]=ADC1_ConvertedValue[i];

					}
					
		/*············fft············*/
					
					for(i=0;i<FFT_LENGTH;i++)//生成信号序列
					{
							fft_inputbuf1[2*i] = ADC1_value[ i ];//实部为ADC采样值
							fft_inputbuf1[2*i+1]=0;//虚部全部为0
					}	

					arm_cfft_f32(&arm_cfft_sR_f32_len1024 , fft_inputbuf1 , 0 , 1);
					arm_cmplx_mag_f32(fft_inputbuf1,Amplitude_Data1,FFT_LENGTH/2);	//把运算结果复数求模得幅值 
					

		//			for(i=0;i<FFT_LENGTH/2;i++)//生成信号序列
		//			{
		//				
		//				
		//				printf("ADC1:%f\r\n",Amplitude_Data1[i]);
		//			}	

					Demultiplex(Amplitude_Data1, Wave_Type, Basic_Freq, FFT_LENGTH/2, 640000);//freq*64
					ua=2;
					lcd_adjust();
				}
		/*············end············*/
					force=0;
				adjust_channel_freq(0,(double)Basic_Freq[0],Wave_Type[0]);
				adjust_channel_freq(1,(double)Basic_Freq[1],Wave_Type[1]);
				adjust_channel_phase(0,0,Wave_Type[0]);
				adjust_channel_phase(1,0,Wave_Type[1]);
				now_pha_A=0;
				now_pha_B=0;
				get_phaseV(Vot_old, 2, 3);
				
		/*···········波形调整·············*/
				freq_word=2684355.0f/100000.0f*Basic_Freq[0];
				real_freq_word[0]=(int)(freq_word+0.1);
				real_freq_word[2]=real_freq_word[0]+1;
				
				delay_flag[0]=4-(int)(	(freq_word-real_freq_word[0])/0.25f+0.5f	)	;
				delay_flag[0]*=step_beishu;				
					
				freq_word=2684355.0f/100000.0f*Basic_Freq[1];
				real_freq_word[1]=(int)(freq_word+0.1);
				real_freq_word[3]=real_freq_word[1]+1;		
				
				delay_flag[1]=4-(int)(	(freq_word-real_freq_word[1])/0.25f+0.5f	)	;		
				delay_flag[1]*=step_beishu;
//				delay_flag[1]-;
			/*············复位·············*/
				flag_A_now_times=delay_flag[0];
				flag_B_now_times=delay_flag[1];
				flag_all_times=0;
				
//				printf("message.txt=\" A'频率字为：%ld和%ld  B'频率字为：%ld和%ld \"\xff\xff\xff",real_freq_word[0],real_freq_word[2],real_freq_word[1],real_freq_word[3]);
//				printf("message.txt=\" A'延时数为：%d  B'延时数为：%d \"\xff\xff\xff",delay_flag[0],delay_flag[1]);

						real_freq[0]=Basic_Freq[0];
						real_freq[1]=Basic_Freq[1];
						
						
		/*···········输入输出相位差·············*/							

						ua=2;
		/*···········相位差·············*/	
			{
				if(flag_phase==1)
				{
					flag_no_adjust=1;
							force=0;
//							adjust_channel_freq(0,Basic_Freq[0],0);
//							real_freq_word[0]=real_freq_word[0];
							ch1_freqword=(u32)(Basic_Freq[1]/Basic_Freq[0])*(u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f);
							real_freq_word[1]=ch1_freqword;
					
								t=(5.0f*(float)Basic_Freq[0]/(float)Basic_Freq[1]);
						ua=1;
						//printf("t=%f，%d\r\n",t,screen_fi);
//							fi_temp=-(float)screen_fi*t;
//							if(fi_temp<0)
//							{
//									fi_temp=fi_temp+360.0f;
//								
//							}
					
					//printf("fi_temp=%f，\r\n",fi_temp);
									force=1;
							
								  wave_flag=1;
									AD9833_Reset();								
									wave_flag=0;
									AD9833_Reset();
		
			
					if(Basic_Freq[1]/Basic_Freq[0]==2)
					{
							together_phase(0,(float)screen_fi*5.0f+1.0f);
							together_phase(0,(float)screen_fi*5.0f+1.0f);
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
					
					}
						else				if(Basic_Freq[1]/Basic_Freq[0]==3)
					{
							together_phase(0,(float)screen_fi*5.0f+1.5f);
							together_phase(0,(float)screen_fi*5.0f+1.5f);
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
					
					}
						else			if(Basic_Freq[1]/Basic_Freq[0]==4)	
					{
							together_phase(0,(float)screen_fi*5.0f+2.0f);
							together_phase(0,(float)screen_fi*5.0f+2.0f);
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
					
					}
									else			if(Basic_Freq[1]/Basic_Freq[0]==5)	
					{
							together_phase(0,(float)screen_fi*5.0f+3.0f);
							together_phase(0,(float)screen_fi*5.0f+3.0f);
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);	
							together_freq((u32)(2684355.0f/100000.0f*Basic_Freq[0]+0.5f),real_freq_word[1]);						
					
					}
//									together_phase(fi_temp,0);
//							delay_us(10);
								
//									together_phase(fi_temp,0);

							
							
									ua=2;
				
				}
			}
				ua=2;
				printf("message.txt=\"分解完成！\"\xff\xff\xff");
				
				/*·············随时观测幅值··············*/
				
							
				/*··········· END ·············*/				
				flag_phase=0;
				flag3=1;
				wave_A_exist=1;
				wave_B_exist=1;
		}
	}	 
}



void lcd_adjust()
{
			printf("plus.aph=127\xff\xff\xff");
			printf("plus.aph=127\xff\xff\xff");
			if(Wave_Type[0]==0)
			{
//				ua=1;
//				printf("波形1是正弦波,");

				printf("ch0_tri.aph=0\xff\xff\xff");
				printf("ch0_sin.aph=127\xff\xff\xff");
				printf("ch0_wave.txt=\"正弦波\"\xff\xff\xff");
			}
			else
			{
//				ua=1;
//				printf("波形1是三角波,");

				printf("ch0_tri.aph=127\xff\xff\xff");
				printf("ch0_sin.aph=0\xff\xff\xff");
				printf("ch0_wave.txt=\"三角波\"\xff\xff\xff");
			
			}
//				printf("频率:%ld\r\n",Basic_Freq[0]);
				printf("ch0_freq.txt=\"%.2fkHz\"\xff\xff\xff",(float)(Basic_Freq[0]/1000));
			
						if(Wave_Type[1]==0)
			{
//				printf("波形2是正弦波,");
				printf("ch1_tri.aph=0\xff\xff\xff");
				printf("ch1_sin.aph=127\xff\xff\xff");		
				printf("ch1_wave.txt=\"正弦波\"\xff\xff\xff");				
			}
			else
			{
				printf("ch1_tri.aph=127\xff\xff\xff");
				printf("ch1_sin.aph=0\xff\xff\xff");
				printf("ch1_wave.txt=\"三角波\"\xff\xff\xff");
			}
//				printf("波形2是三角波,");
//			printf("频率:%ld\r\n",Basic_Freq[1]);
			printf("ch1_freq.txt=\"%.2fkHz\"\xff\xff\xff",(float)(Basic_Freq[1]/1000));
			printf("message.txt=\"已获取频谱，可点击右方查看，正在复现波形...\"\xff\xff\xff");


}


#include "pid_phase.h"
#include "math.h"
#include "usart.h"
#include "ADS8688.h"
#include "stdlib.h"
#include "AD9833.h"
#include "calculate.h"

	

#define find_range 9
#define find_times 3

double judge1=0;
double judge2=0;

	
extern	uint32_t Basic_Freq[2];
extern	uint16_t Wave_Type[2];






void get_phaseV(float * vot, uint8_t chnum, uint8_t times)
{
	uint8_t i=0;
	uint32_t t[2]={0};
	uint16_t v[2]={0};
	for(i=0;i<times;i++)
	{
		HAL_Delay(1);
		Get_AUTO_RST_Mode_Data(v, chnum);
		t[0]+=v[0];
		t[1]+=v[1];
	}
	t[0]/=times;
	t[1]/=times;

	vot[0] = (float)(((float)t[0]-32767.0f)/32767.0f*5120.0f);//输入范围±5.12V
	vot[1] = (float)(((float)t[1]-32767.0f)/32767.0f*5120.0f);
}
	


/*
	times--取几个斜率
	sample_num--每个点采几次作为当前电压值
	delay_time--斜率的时间 //开始可以大一点，待研究
*/

uint32_t get_deltV(uint8_t times,uint8_t sample_num,uint8_t delay_time)
{
	uint16_t i=0,j=0;
//	uint16_t value[sample_num]={0};
	uint16_t value = 0;
	long int first_error = 0, second_error = 0;
	uint32_t error = 0;
	uint32_t min_err0r=10000;
	uint32_t temp;
	for(j=0; j<times; j++)
	{
//		v_phase=abs(Get_AUTO_RST_Mode_Data(0)-Get_AUTO_RST_Mode_Data(0));
		
/*	每次取的前一个点和后一个点，算完均值算斜率		*/
		
		for(i=0; i < sample_num; i++)
		{
			Get_AUTO_RST_Mode_Data(& value, 1);
//			printf("%d\r\n",value);
			first_error += value;
		}	
			first_error/=sample_num;
		HAL_Delay(delay_time);
		
		for(i=0; i < sample_num; i++)
		{
			Get_AUTO_RST_Mode_Data(& value, 1);
			second_error += value;
		}	
			second_error/=sample_num;
		
/*	每次取的前一个点和后一个点，算完均值算斜率		*/
		temp=abs(first_error-second_error);
		
		if (temp<min_err0r)
			min_err0r=temp;
		error += temp;

	}
		error = (error) / (times);
	
//		printf("error: %d\r\n", error);
	
		return error;  
}









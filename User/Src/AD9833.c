
#include "stm32f4xx.h"                  // Device header

#include "AD9833.h"		
#include "delay.h"	

#include "usart.h"
u32 ch0_freqword=0;
u32 ch1_freqword=0;
u8 wave_flag=1;
u8 force=0;
//时钟速率为25 MHz时， 可以实现0.1 Hz的分辨率；而时钟速率为1 MHz时，则可以实现0.004 Hz的分辨率。
//调整参考时钟修改此处即可。
#define FCLK 10000000	//设置参考时钟25MHz，板默认板载晶振频率25Mhz。

#define RealFreDat    268435456.0/FCLK//总的公式为 Fout=（Fclk/2的28次方）*28位寄存器的值

/************************************************************
** 函数名称 ：void AD983_GPIO_Init(void)  
** 函数功能 ：初始化控制AD9833需要用到的IO口
** 入口参数 ：无
** 出口参数 ：无
** 函数说明 ：无
**************************************************************/


void set_clock(void)
{
		GPIO_InitTypeDef GPIO_InitStructure;

	RCC_AHB1PeriphClockCmd (RCC_AHB1Periph_GPIOC,ENABLE);
	
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;	
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_Init(GPIOC, &GPIO_InitStructure);
	
	GPIO_PinAFConfig(GPIOC,GPIO_Pin_9,GPIO_AF_MCO);//复用模式
	
	RCC_MCO2Config(RCC_MCO2Source_HSE, RCC_MCO2Div_2);//1分频	RCC_MCO2Source_PLLI2SCLK



}

void adjust_channel_freq(char ch,double freq,char type)
{
	wave_flag=ch;
	if(type==0)//正弦
	AD9833_SetFrequencyQuick(freq,AD9833_OUT_SINUS);
	else if(type==1)//三角
	AD9833_SetFrequencyQuick(freq,AD9833_OUT_TRIANGLE);

}

void together_freq(u32 freq_A, u32 freq_B)
{
	//AD9833_SetFrequency(AD9833_REG_FREQ0, freq_A, freq_B);
	
	unsigned short freqHi_A = AD9833_REG_FREQ0;
	unsigned short freqLo_A = AD9833_REG_FREQ0;
	unsigned short freqHi_B = AD9833_REG_FREQ0;
	unsigned short freqLo_B = AD9833_REG_FREQ0;
	
	unsigned long val_A = freq_A;
	unsigned long val_B = freq_B;
	
	unsigned char data_A[5] = {0x03, 0x00, 0x00};	
	unsigned char data_B[5] = {0x03, 0x00, 0x00};
	
	freqHi_A |= (val_A & 0xFFFC000) >> 14 ;
	freqLo_A |= (val_A & 0x3FFF);
	freqHi_B |= (val_B & 0xFFFC000) >> 14 ;
	freqLo_B |= (val_B & 0x3FFF);
	
	data_A[1] = (unsigned char)(((AD9833_B28 | AD9833_OUT_SINUS) & 0xFF00) >> 8);
	data_A[2] = (unsigned char)(((AD9833_B28 | AD9833_OUT_SINUS) & 0x00FF) >> 0);
	
	data_B[1] = (unsigned char)(((AD9833_B28 | AD9833_OUT_SINUS) & 0xFF00) >> 8);
	data_B[2] = (unsigned char)(((AD9833_B28 | AD9833_OUT_SINUS) & 0x00FF) >> 0);
	
	together_SPI_Write(data_A, data_B, 2);
	
	data_A[1] = (unsigned char)((freqLo_A & 0xFF00) >> 8);
	data_A[2] = (unsigned char)((freqLo_A & 0x00FF) >> 0);
	
	data_B[1] = (unsigned char)((freqLo_B & 0xFF00) >> 8);
	data_B[2] = (unsigned char)((freqLo_B & 0x00FF) >> 0);
	
	together_SPI_Write(data_A, data_B, 2);
	
	data_A[1] = (unsigned char)((freqHi_A & 0xFF00) >> 8);
	data_A[2] = (unsigned char)((freqHi_A & 0x00FF) >> 0);
	
	data_B[1] = (unsigned char)((freqHi_B & 0xFF00) >> 8);
	data_B[2] = (unsigned char)((freqHi_B & 0x00FF) >> 0);
	
	together_SPI_Write(data_A, data_B, 2);
}

//设置相位，0-360 double类型
void adjust_channel_phase(char ch,double phase,char type)
{
	u16 pha=0;
	pha=(u16)((float)phase*4096.0f/360.0f);
	wave_flag=ch;
	AD9833_SetPhase(AD9833_REG_PHASE0,pha);
}

void together_phase(double phase_A, double phase_B)
{
	u16 pha_A=0, pha_B=0;
	unsigned short phase_word_A = AD9833_REG_PHASE0;	
	unsigned short phase_word_B = AD9833_REG_PHASE0;
	unsigned char data_A[5] = {0x03, 0x00, 0x00};	
	unsigned char data_B[5] = {0x03, 0x00, 0x00};	
	
	pha_A=(u16)((float)phase_A*4096.0f/360.0f+0.5f);
	pha_B=(u16)((float)phase_B*4096.0f/360.0f+0.5f);
	
	printf("相位字：%d,%d\r\n",pha_A,pha_B);

	//--------- 
	phase_word_A |= pha_A;
	phase_word_B |= pha_B;
	
	data_A[1] = (unsigned char)((phase_word_A & 0xFF00) >> 8);
	data_A[2] = (unsigned char)((phase_word_A & 0x00FF) >> 0);
	
	data_B[1] = (unsigned char)((phase_word_B & 0xFF00) >> 8);
	data_B[2] = (unsigned char)((phase_word_B & 0x00FF) >> 0);
	//--------
	together_SPI_Write(data_A, data_B, 2);
}

void together_SPI_Write(unsigned char* data_A, unsigned char* data_B, unsigned char bytesNumber)
{
	unsigned char i,j; 
	unsigned char writeData_A[5] = {0,0, 0, 0, 0};
	unsigned char writeData_B[5] = {0,0, 0, 0, 0};
	
	for(i = 0;i < bytesNumber;i ++)
	{
		writeData_A[i] = data_A[i + 1];
		writeData_B[i] = data_B[i + 1];
	}
	
	AD9833_SCLK=1; 
	AD9833_SCLK1=1;
	
	
    AD9833_FSYNC=0; 
	AD9833_FSYNC1=0; 
	
	for(i = 0; i < bytesNumber; i++) 
	{
		for(j=0 ;j<8 ;j++)      
		{ 
			//------A 每一位
			if(writeData_A[i] & 0x80) 
			  AD9833_SDATA=1; 
			else 
			  AD9833_SDATA=0; 
			
			//------B 每一位
			if(writeData_B[i] & 0x80) 
			  AD9833_SDATA1=1; 
			else 
			  AD9833_SDATA1=0; 

			AD9833_SCLK1=0;			
			AD9833_SCLK=0; 

			
			writeData_A[i] <<= 1;
			writeData_B[i] <<= 1;
			
			AD9833_SCLK1=1;			
			AD9833_SCLK=1; 

		} 
	}
	AD9833_SDATA1=1; 	
    AD9833_SDATA=1; 

	AD9833_FSYNC1=1;	
   AD9833_FSYNC=1; 	

 
	
}

void AD983_GPIO_Init(void) 
{

    GPIO_InitTypeDef GPIO_InitStructure ; 
	/* 打开GPIO时钟 */
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB, ENABLE);	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOD, ENABLE);
	/* 配置几个推挽输出IO */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13 | GPIO_Pin_12 | GPIO_Pin_15;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;  //复用推挽输出
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
	GPIO_Init(GPIOB, &GPIO_InitStructure);
		GPIO_Init(GPIOD, &GPIO_InitStructure);
	AD9833_SCLK=1;
	AD9833_SCLK1=1;
	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);	
		GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
	GPIO_Init(GPIOC, &GPIO_InitStructure);
} 

/**********************************************************************************************
** 函数名称 ：unsigned char AD9833_SPI_Write(unsigned char* data,unsigned char bytesNumber)
** 函数功能 ：使用模拟SPI向AD9833写数据
** 入口参数 ：* data:写入数据缓冲区,第一个字节是寄存器地址；第二个字节开始要写入的数据。
						bytesNumber: 要写入的字节数
** 出口参数 ：无
** 函数说明 ：无
************************************************************************************************/
unsigned char AD9833_SPI_Write(unsigned char* data,unsigned char bytesNumber)
{
  unsigned char i,j; 
	unsigned char writeData[5]	= {0,0, 0, 0, 0};
if(wave_flag==0)
{	
    AD9833_SCLK=1; 
    AD9833_FSYNC=0 ; 

	for(i = 0;i < bytesNumber;i ++)
	{
		writeData[i] = data[i + 1];
	}
	
	for(i=0 ;i<bytesNumber ;i++) 
	{
    for(j=0 ;j<8 ;j++)      
		{ 
        if(writeData[i] & 0x80) 
          AD9833_SDATA=1; 
        else 
          AD9833_SDATA=0; 

        AD9833_SCLK=0; 
        writeData[i] <<= 1; 
        AD9833_SCLK=1; 
    } 
	}
    AD9833_SDATA=1; 
    AD9833_FSYNC=1; 
}	
else 
if(wave_flag==1)
{
    AD9833_SCLK1=1; 
    AD9833_FSYNC1=0 ; 


	for(i = 0;i < bytesNumber;i ++)
	{
		writeData[i] = data[i + 1];
	}
	
	for(i=0 ;i<bytesNumber ;i++) 
	{
    for(j=0 ;j<8 ;j++)      
		{ 
        if(writeData[i] & 0x80) 
          AD9833_SDATA1=1; 
        else 
          AD9833_SDATA1=0; 

        AD9833_SCLK1=0; 
        writeData[i] <<= 1; 
        AD9833_SCLK1=1; 
    } 
	}
    AD9833_SDATA1=1; 
    AD9833_FSYNC1=1; 
}		
		return i;
}

/************************************************************
** 函数名称 ：void AD9833_Init(void)  
** 函数功能 ：初始化控制AD9833需要用到的IO口及寄存器
** 入口参数 ：无
** 出口参数 ：无
** 函数说明 ：无
**************************************************************/
void AD9833_Init(void)
{
	
	//set_clock();
	delay_ms(500);
	AD983_GPIO_Init();
	wave_flag=0;
    
    AD9833_SetRegisterValue(AD9833_REG_CMD | AD9833_RESET);
		
		AD9833_Reset();
	delay_ms(10);
	wave_flag=1;
	AD9833_SetRegisterValue(AD9833_REG_CMD | AD9833_RESET);
		AD9833_Reset();
	delay_ms(10);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_Reset(void)  
** 函数功能 ：设置AD9833的复位位
** 入口参数 ：无
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_Reset(void)
{
	AD9833_SetRegisterValue(AD9833_REG_CMD | AD9833_RESET);
	delay_ms(10);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_ClearReset(void)  
** 函数功能 ：清除AD9833的复位位。
** 入口参数 ：无
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_ClearReset(void)
{
	AD9833_SetRegisterValue(AD9833_REG_CMD);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_SetRegisterValue(unsigned short regValue)
** 函数功能 ：将值写入寄存器
** 入口参数 ：regValue：要写入寄存器的值。
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_SetRegisterValue(unsigned short regValue)
{
	unsigned char data[5] = {0x03, 0x00, 0x00};	
	
	data[1] = (unsigned char)((regValue & 0xFF00) >> 8);
	data[2] = (unsigned char)((regValue & 0x00FF) >> 0);
	AD9833_SPI_Write(data,2);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_SetFrequencyQuick(float fout,unsigned short type)
** 函数功能 ：写入频率寄存器
** 入口参数 ：val：要写入的频率值。
**						type：波形类型；AD9833_OUT_SINUS正弦波、AD9833_OUT_TRIANGLE三角波、AD9833_OUT_MSB方波
** 出口参数 ：无
** 函数说明 ：时钟速率为25 MHz时， 可以实现0.1 Hz的分辨率；而时钟速率为1 MHz时，则可以实现0.004 Hz的分辨率。
*******************************************************************************************/
void AD9833_SetFrequencyQuick(float fout,unsigned short type)
{
	AD9833_SetFrequency(AD9833_REG_FREQ0, fout,type);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_SetFrequency(unsigned short reg, float fout,unsigned short type)
** 函数功能 ：写入频率寄存器
** 入口参数 ：reg：要写入的频率寄存器。
**						val：要写入的值。
**						type：波形类型；AD9833_OUT_SINUS正弦波、AD9833_OUT_TRIANGLE三角波、AD9833_OUT_MSB方波
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_SetFrequency(unsigned short reg, float fout,unsigned short type)
{
	unsigned short freqHi = reg;
	unsigned short freqLo = reg;
	unsigned long val=RealFreDat*fout;
	if(force==1)
	{
			val=(u32)fout;
	}
	freqHi |= (val & 0xFFFC000) >> 14 ;
	freqLo |= (val & 0x3FFF);
	AD9833_SetRegisterValue(AD9833_B28|type);
//	printf("val:%ld\r\n",val);
	
	if(force==0)
	ch0_freqword=val;
	
	AD9833_SetRegisterValue(freqLo);
	AD9833_SetRegisterValue(freqHi);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_SetPhase(unsigned short reg, unsigned short val)
** 函数功能 ：写入相位寄存器。
** 入口参数 ：reg：要写入的相位寄存器。
**						val：要写入的值。
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_SetPhase(unsigned short reg, unsigned short val)
{
	unsigned short phase = reg;
	phase |= val;
	AD9833_SetRegisterValue(phase);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_Setup(unsigned short freq, unsigned short phase,unsigned short type)
** 函数功能 ：写入相位寄存器。
** 入口参数 ：freq：使用的频率寄存器。
							phase：使用的相位寄存器。
							type：要输出的波形类型。
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_Setup(unsigned short freq, unsigned short phase,unsigned short type)
{
	unsigned short val = 0;
	
	val = freq | phase | type;
	AD9833_SetRegisterValue(val);
}

/*****************************************************************************************
** 函数名称 ：void AD9833_SetWave(unsigned short type)
** 函数功能 ：设置要输出的波形类型。
** 入口参数 ：type：要输出的波形类型。
** 出口参数 ：无
** 函数说明 ：无
*******************************************************************************************/
void AD9833_SetWave(unsigned short type)
{
	AD9833_SetRegisterValue(type);
}









#include"stm32f10x_conf.h"
#include"main.h"

#define DAISY_IN_H GPIO_SetBits(GPIOD,GPIO_Pin_9)
#define DAISY_IN_L GPIO_ResetBits(GPIOD,GPIO_Pin_9)
#define SCLK_H GPIO_SetBits(GPIOD,GPIO_Pin_10)
#define SCLK_L GPIO_ResetBits(GPIOD,GPIO_Pin_10)
#define nCS_H GPIO_SetBits(GPIOD,GPIO_Pin_11)
#define nCS_L GPIO_ResetBits(GPIOD,GPIO_Pin_11)
#define RST_PD_H GPIO_SetBits(GPIOD,GPIO_Pin_13)
#define RST_PD_L GPIO_ResetBits(GPIOD,GPIO_Pin_13)
#define SDI_H GPIO_SetBits(GPIOD,GPIO_Pin_15)
#define SDI_L GPIO_ResetBits(GPIOD,GPIO_Pin_15)
#define SDO GPIO_ReadInputDataBit(GPIOD,GPIO_Pin_8)

//Command Register 
#define NO_OP		0X0000//datasheet P43."Table 6. Command Register Map"
#define STDBY		0X8200//datasheet P43."Table 6. Command Register Map"
#define PWR_DN  	0X8300//datasheet P43."Table 6. Command Register Map"
#define RST	        0X8500//datasheet P43."Table 6. Command Register Map"
#define AUTO_RST	0XA000//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_0	0XC000//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_1	0XC400//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_2	0XC800//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_3	0XCC00//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_4	0XD000//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_5	0XD400//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_6	0XD800//datasheet P43."Table 6. Command Register Map"
#define MAN_Ch_7	0XDC00//datasheet P43."Table 6. Command Register Map"
#define MAN_AUX		0XE000//datasheet P43."Table 6. Command Register Map"


void GPIO_Configuration(void);
void RCC_Configuration(void);
void NVIC_Configuration(void);
void Delay(uint32_t nCount);
void ADS8688_SPI_WB(uint8_t com);
uint8_t ADS8688_SPI_RB(void);
uint8_t ADS8688_INIT(void);
void ADS8688_WriteCommandReg(uint16_t command);//写ADS8688命令寄存器
u16 Get_MAN_Ch_n_Mode_Data(void);
void MAN_Ch_n_Mode(uint16_t ch);//选择输入通道
void Set_CH_Range_Select(uint8_t ch,uint8_t range); //设置各个通道的范围
void Get_AUTO_RST_Mode_Data(uint16_t* outputdata, uint8_t chnum);
void ADS8688_Write_Program_Register(uint8_t Addr,uint8_t data);
void AUTO_RST_Mode(void);
uint8_t test;
uint16_t value[8];



int main(void)//8通道自动扫描转换示例
{
  RCC_Configuration();
  GPIO_Configuration();
  NVIC_Configuration();
  
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test=ADS8688_INIT();
  Delay(0x1fff);
  
  ADS8688_Write_Program_Register(0x02,0x00);//所有通道退出低功耗状态
  ADS8688_Write_Program_Register(0x01,0xff);//使能所有通道
  
  Set_CH_Range_Select(0X05,0x02);//设置通道0的输入范围：0.625*Vref
  Set_CH_Range_Select(0X06,0x02);//设置通道1的输入范围：0.625*Vref
  Set_CH_Range_Select(0X07,0x02);//设置通道2的输入范围：0.625*Vref
  Set_CH_Range_Select(0X08,0x02);//设置通道3的输入范围：0.625*Vref
  Set_CH_Range_Select(0X09,0x02);//设置通道4的输入范围：0.625*Vref
  Set_CH_Range_Select(0X0a,0x02);//设置通道5的输入范围：0.625*Vref
  Set_CH_Range_Select(0X0b,0x02);//设置通道6的输入范围：0.625*Vref
  Set_CH_Range_Select(0X0c,0x02);//设置通道7的输入范围：0.625*Vref
  //0x00 -> +-2.5*ref
  //0x01 -> +-1.25*ref
  //0x02 -> +-0.625*ref
  //0x03 -> +2.5*ref
  //0x04 -> +1.25*ref
  
  AUTO_RST_Mode();//进入自动扫描模式
  while(1)
  {
    Get_AUTO_RST_Mode_Data(value,8);//自动扫描模式，自动扫描并转换8通道。转换数据存与Value数组中
  }
}


/*
int main(void)//读取单通道数据示例
{
  RCC_Configuration();
  GPIO_Configuration();
  NVIC_Configuration();
  
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test=ADS8688_INIT();
  Delay(0x1fff);
  
  ADS8688_Write_Program_Register(0x02,0x00);//所有通道退出低功耗状态
  ADS8688_Write_Program_Register(0x01,0xff);//使能所有通道
  Set_CH_Range_Select(0X05,0x00);//设置通道0的输入范围：2.5*Vref
  MAN_Ch_n_Mode(MAN_Ch_0);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();//读取0通道数据，对应硬件通道的CH1
  }
}
*/


/*
int main(void)//读取辅助通道数据，即AUX通道，此通道为直接输入至ADC，无PGA，输入范围为0-4.096V。
{
  RCC_Configuration();
  GPIO_Configuration();
  NVIC_Configuration();
  
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test=ADS8688_INIT();
  Delay(0x1fff);
  
  MAN_Ch_n_Mode(MAN_AUX);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();//读取辅助通道数据
  }
}

*/


void AUTO_RST_Mode(void)//进入自动扫描模式
{
  ADS8688_WriteCommandReg(AUTO_RST);
}


void Get_AUTO_RST_Mode_Data(uint16_t* outputdata, uint8_t chnum)
{
  //读取扫描通道序列的AD转换数据code到变量数组中
  u8 i=0,datal=0,datah=0;
  u16 data=0;
  for (i=0; i<chnum; i++)
  {
    nCS_L;
    ADS8688_SPI_WB(0X00);
    ADS8688_SPI_WB(0X00);
    datah = ADS8688_SPI_RB();;
    datal = ADS8688_SPI_RB();;
    nCS_H;
    data = datah<<8 | datal;	//高位在前，低位在后
    *(outputdata+i) = data;
  }
}

uint16_t Get_MAN_Ch_n_Mode_Data(void)
{
  u8 datah=0,datal=0;
  nCS_L;
  ADS8688_SPI_WB(0X00);
  ADS8688_SPI_WB(0X00);
  datah = ADS8688_SPI_RB();
  datal = ADS8688_SPI_RB();
  nCS_H;
  return (datah<<8 | datal);
}

void MAN_Ch_n_Mode(uint16_t ch)//手动模式
{
  ADS8688_WriteCommandReg(ch);	
}


void ADS8688_Write_Program_Register(uint8_t Addr,uint8_t data)
{
  nCS_L;
  ADS8688_SPI_WB(Addr<<1| 0X01);
  ADS8688_SPI_WB(data);
  nCS_H;
}

void Set_CH_Range_Select(uint8_t ch,uint8_t range) //设置各个通道的范围
{
  ADS8688_Write_Program_Register(ch,range);
}



u8 ADS8688_READ_Program_Register(uint8_t Addr)
{
  u8 data = 0;
  nCS_L;
  ADS8688_SPI_WB(Addr<<1);
  data = ADS8688_SPI_RB();
  data = ADS8688_SPI_RB();
  nCS_H;
  return data;
}

void Enter_RESET_MODE(void)//软件复位模式，复位 program registers
{
  ADS8688_WriteCommandReg(RST);
}

void ADS8688_WriteCommandReg(uint16_t command)//写ADS8688命令寄存器
{
  nCS_L;
  ADS8688_SPI_WB(command>>8 & 0XFF);
  ADS8688_SPI_WB(command & 0XFF);
  nCS_H;
}

uint8_t ADS8688_INIT(void)
{
  uint8_t i;
  Enter_RESET_MODE();
  ADS8688_Write_Program_Register(0X01,0XFF);
  i = ADS8688_READ_Program_Register(0X01);
  return i;
}


uint8_t ADS8688_SPI_RB(void)
{
  uint8_t Rdata=0;
  //nCS_L;
  for(uint8_t s=0;s<8;s++)
  {
    Rdata<<=1;
    SCLK_H;
    if(SDO)
    {
      Rdata|=0x01;
    }
    else
    {
      Rdata&=0xFE;
    }
    SCLK_L;
  }
  return Rdata;
}


void ADS8688_SPI_WB(uint8_t com)
{
  uint8_t com_temp=com;
  nCS_L;
  for(uint8_t s=0;s<8;s++)
  {
    if(com_temp&0x80)
    {
      SDI_H;
    }
    else
    {
      SDI_L;
    }
    SCLK_H;
    com_temp<<=1;
    SCLK_L;
  }
}



void RCC_Configuration(void)
{
  ErrorStatus HSEStartUpStatus;
  RCC_DeInit();
  RCC_HSEConfig(RCC_HSE_ON);
  HSEStartUpStatus=RCC_WaitForHSEStartUp();
  if(HSEStartUpStatus==SUCCESS)
  {
    RCC_HCLKConfig(RCC_SYSCLK_Div1);
    RCC_PCLK2Config(RCC_HCLK_Div1);
    RCC_PCLK1Config(RCC_HCLK_Div2);
    FLASH_SetLatency(FLASH_Latency_2);
    FLASH_PrefetchBufferCmd(FLASH_PrefetchBuffer_Enable);
    RCC_PLLConfig(RCC_PLLSource_HSE_Div1,RCC_PLLMul_9);
    RCC_PLLCmd(ENABLE);
    while(RCC_GetFlagStatus(RCC_FLAG_PLLRDY)==RESET);
    RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);
   while(RCC_GetSYSCLKSource()!=0x08);
  }
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD|RCC_APB2Periph_GPIOG,ENABLE);
}



void Delay(uint32_t nCount)
{
  for(; nCount != 0; nCount--);
}



void NVIC_Configuration(void)
{
  NVIC_InitTypeDef NVIC_InitStructure;
#ifdef VECT_TAB_RAM
  NVIC_SetVectorTable(NVIC_VectTab_RAM,0x0);
#else
  NVIC_SetVectorTable(NVIC_VectTab_FLASH,0x0);
#endif
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_0);
  NVIC_InitStructure.NVIC_IRQChannel=TIM1_UP_IRQn;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=0;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority=0;
  NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;
  NVIC_Init(&NVIC_InitStructure);
//CAN接收中断初始化
  NVIC_InitStructure.NVIC_IRQChannel = USB_LP_CAN1_RX0_IRQn;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
  NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&NVIC_InitStructure);
  /* Enable the USART1 Interrupt */
  NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
  NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&NVIC_InitStructure);
}


void GPIO_Configuration(void)
{
  GPIO_InitTypeDef GPIO_InitStructure;
  /***********************************************************************///ADC INTERFACE
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9|GPIO_Pin_10|GPIO_Pin_11|GPIO_Pin_12|GPIO_Pin_13|GPIO_Pin_14|GPIO_Pin_15;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
  GPIO_Init(GPIOD, &GPIO_InitStructure);
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8;//SDO
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
  GPIO_Init(GPIOD, &GPIO_InitStructure);
}



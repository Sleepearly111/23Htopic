#include "ADS8688.h"

uint8_t test;

static void Enter_RESET_MODE(void)//软件复位模式，复位 program registers
{
    ADS8688A_WriteCommandReg(RST);
}

void ads8688_set(void)//CH0 CH1进入自动扫描
{
    RST_PD_H;
    DAISY_IN_L;
    Delay(0x1FFFU);

    test = ADS8688A_INIT();
    Delay(0x1FFFU);

    //只使能两个通道
    ADS8688A_Write_Program_Register(0x02U, 0xFCU); //其他的不关闭，不用的通道进入低功耗状态
    ADS8688A_Write_Program_Register(0x01U, 0x03U); // Enable CH0, CH1

    Set_CH_Range_Select(0x05U, 0x01U); // 通道0的输入范围: +-2.5*Vref
    Set_CH_Range_Select(0x06U, 0x01U); // 通道1的输入范围: +-2.5*Vref

    AUTO_RST_Mode(); //进入自动扫描模式
}

/*
void ads8688_example(void)//8通道转换示例
{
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
    //0x00 -> +-2.5*Vref
    //0x01 -> +-1.25*Vref
    //0x02 -> +-0.625*Vref
    //0x05 -> +2.5*Vref
    //0x06 -> +1.25*Vref

    AUTO_RST_Mode();//进入自动扫描模式
    while(1)
    {
        Get_AUTO_RST_Mode_Data(value,8);//自动扫描模式，自动扫描并转换8通道。转换数据存与Value数组中
    }
}
*/

/*
int main(void)//读取单通道数据示例
{
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test = ADS8688A_INIT();
  Delay(0x1fff);

  ADS8688A_Write_Program_Register(0x02,0x00);//所有通道退出低功耗状态
  ADS8688A_Write_Program_Register(0x01,0xff);//使能所有通道
  Set_CH_Range_Select(0X05,0x00);//设置通道0的输入范围：2.5*Vref
  MAN_Ch_n_Mode(MAN_Ch_0);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();//读取0通道数据，对应硬件通道的CH1
  }
}
*/

/*
int main(void) //读取辅助通道数据，即AUX通道，此通道为直接输入至ADC，无PGA，输入范围为0-4.096V。
{
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test = ADS8688A_INIT();
  Delay(0x1fff);

  MAN_Ch_n_Mode(MAN_AUX);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();//读取辅助通道数据
  }
}
*/

void AUTO_RST_Mode(void) //进入自动扫描模式
{
    ADS8688A_WriteCommandReg(AUTO_RST);
}

void Get_AUTO_RST_Mode_Data(uint16_t* outputdata, uint8_t chnum)
{
    //读取扫描通道序列的AD转换数据code到变量数组中
    for (uint8_t i = 0U; i < chnum; i++) {
        uint8_t datah;
        uint8_t datal;

        nCS_L;
        ADS8688A_SPI_WB(0x00U);
        ADS8688A_SPI_WB(0x00U);
        datah = ADS8688A_SPI_RB();
        datal = ADS8688A_SPI_RB();
        nCS_H;

       //高位在前，低位在后
        outputdata[i] = (uint16_t)(((uint16_t)datah << 8) | datal);
    }
}

uint16_t Get_MAN_Ch_n_Mode_Data(void)
{
    uint8_t datah;
    uint8_t datal;

    nCS_L;
    ADS8688A_SPI_WB(0x00U);
    ADS8688A_SPI_WB(0x00U);
    datah = ADS8688A_SPI_RB();
    datal = ADS8688A_SPI_RB();
    nCS_H;

    return (uint16_t)(((uint16_t)datah << 8) | datal);
}

void MAN_Ch_n_Mode(uint16_t ch) //手动模式
{
    ADS8688A_WriteCommandReg(ch);
}

void ADS8688A_Write_Program_Register(uint8_t Addr, uint8_t data)
{
    nCS_L;
    ADS8688A_SPI_WB((uint8_t)((Addr << 1U) | 0x01U));
    ADS8688A_SPI_WB(data);
    nCS_H;
}

void Set_CH_Range_Select(uint8_t ch, uint8_t range) //设置各个通道的范围
{
    ADS8688A_Write_Program_Register(ch, range);
}

uint8_t ADS8688A_READ_Program_Register(uint8_t Addr)
{
    uint8_t data;

    nCS_L;
    ADS8688A_SPI_WB((uint8_t)(Addr << 1U));
    (void)ADS8688A_SPI_RB();
    data = ADS8688A_SPI_RB();
    nCS_H;

    return data;
}

void ADS8688A_WriteCommandReg(uint16_t command) //写ADS8688命令寄存器
{
    nCS_L;
    ADS8688A_SPI_WB((uint8_t)((command >> 8) & 0xFFU));
    ADS8688A_SPI_WB((uint8_t)(command & 0xFFU));
    nCS_H;
}

uint8_t ADS8688A_INIT(void)
{
    uint8_t i;

    Delay(0x1FFFU);

    Enter_RESET_MODE();
    ADS8688A_Write_Program_Register(0x01U, 0xFFU);
    i = ADS8688A_READ_Program_Register(0x01U);

    return i;
}

uint8_t ADS8688A_SPI_RB(void)
{
    uint8_t rdata = 0U;
    uint8_t s;

    for (s = 0U; s < 8U; s++) {
        rdata <<= 1U;
        SCLK_H;
        if (SDO == GPIO_PIN_SET) {
            rdata |= 0x01U;
        }
        SCLK_L;
    }

    return rdata;
}

void ADS8688A_SPI_WB(uint8_t com)
{
    uint8_t com_temp = com;
    uint8_t s;

    nCS_L;
    for (s = 0U; s < 8U; s++) {
        if ((com_temp & 0x80U) != 0U) {
            SDI_H;
        } else {
            SDI_L;
        }
        SCLK_H;
        com_temp <<= 1U;
        SCLK_L;
    }
}

void Delay(uint32_t nCount)
{
    volatile uint32_t count = nCount;
    while (count-- != 0U) {
        __NOP();
    }
}

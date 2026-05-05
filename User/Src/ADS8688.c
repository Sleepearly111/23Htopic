#include "ADS8688.h"

uint8_t test;

static void Enter_RESET_MODE(void)
{
    // Software reset mode, reset program registers
    ADS8688A_WriteCommandReg(RST);
}

void ads8688_set(void) // 8-channel auto-scan conversion example
{
    RST_PD_H;
    DAISY_IN_L;
    Delay(0x1FFFU);

    test = ADS8688A_INIT();
    Delay(0x1FFFU);

    // ADS8688A_Write_Program_Register(0x02, 0x00); // All channels exit low-power
    // ADS8688A_Write_Program_Register(0x01, 0xFF); // Enable all channels

    // Enable only CH0 and CH1
    ADS8688A_Write_Program_Register(0x02U, 0xFCU); // Keep others powered as original setup
    ADS8688A_Write_Program_Register(0x01U, 0x03U); // Enable CH0, CH1

    Set_CH_Range_Select(0x05U, 0x01U); // CH0 range: +-2.5*Vref
    Set_CH_Range_Select(0x06U, 0x01U); // CH1 range: +-2.5*Vref
    // Set_CH_Range_Select(0x07U, 0x00U);

    // ADS8688A_Write_Program_Register(0xA0, 0x03); // Save config

    // Set_CH_Range_Select(0x06,0x03);//CH1: 0.625*Vref
    // Set_CH_Range_Select(0x07,0x03);//CH2: 0.625*Vref
    // Set_CH_Range_Select(0x08,0x03);//CH3: 0.625*Vref
    // Set_CH_Range_Select(0x09,0x02);//CH4: 0.625*Vref
    // Set_CH_Range_Select(0x0A,0x02);//CH5: 0.625*Vref
    // Set_CH_Range_Select(0x0B,0x02);//CH6: 0.625*Vref
    // Set_CH_Range_Select(0x0C,0x02);//CH7: 0.625*Vref

    // 0x00 -> +-2.5*ref
    // 0x01 -> +-1.25*ref
    // 0x02 -> +-0.625*ref
    // 0x03 -> +-0.3125*ref
    // 0x0B -> +-0.15625*ref
    // 0x05 -> +2.5*ref
    // 0x06 -> +1.25*ref
    // 0x07 -> +0.625*ref
    // 0x0F -> +0.3125*ref

    AUTO_RST_Mode(); // Enter auto-scan mode
}

/*
int main(void) // Single-channel read example
{
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test = ADS8688A_INIT();
  Delay(0x1fff);

  ADS8688A_Write_Program_Register(0x02,0x00);
  ADS8688A_Write_Program_Register(0x01,0xff);
  Set_CH_Range_Select(0X05,0x00);
  MAN_Ch_n_Mode(MAN_Ch_0);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();
  }
}
*/

/*
int main(void) // AUX channel read example (0-4.096V)
{
  RST_PD_H;
  DAISY_IN_L;
  Delay(0x1fff);
  test = ADS8688A_INIT();
  Delay(0x1fff);

  MAN_Ch_n_Mode(MAN_AUX);
  while(1)
  {
    value[0]=Get_MAN_Ch_n_Mode_Data();
  }
}
*/

void AUTO_RST_Mode(void) // Enter auto-scan mode
{
    ADS8688A_WriteCommandReg(AUTO_RST);
}

void Get_AUTO_RST_Mode_Data(uint16_t* outputdata, uint8_t chnum)
{
    // Read conversion code of scan sequence into array
    uint8_t i;

    for (i = 0U; i < chnum; i++) {
        uint8_t datah;
        uint8_t datal;

        nCS_L;
        ADS8688A_SPI_WB(0x00U);
        ADS8688A_SPI_WB(0x00U);
        datah = ADS8688A_SPI_RB();
        datal = ADS8688A_SPI_RB();
        nCS_H;

        // MSB first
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

void MAN_Ch_n_Mode(uint16_t ch) // Manual mode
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

void Set_CH_Range_Select(uint8_t ch, uint8_t range) // Set each channel range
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

void ADS8688A_WriteCommandReg(uint16_t command) // Write command register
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

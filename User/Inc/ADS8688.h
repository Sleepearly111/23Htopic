#ifndef __ADS8688_H
#define __ADS8688_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

void ads8688_set(void);
void Delay(uint32_t nCount);
void ADS8688A_SPI_WB(uint8_t com);
uint8_t ADS8688A_SPI_RB(void);
uint8_t ADS8688A_INIT(void);

// Write ADS8688 command register
void ADS8688A_WriteCommandReg(uint16_t command);
uint8_t ADS8688A_READ_Program_Register(uint8_t Addr);

uint16_t Get_MAN_Ch_n_Mode_Data(void);
// Select input channel in manual mode
void MAN_Ch_n_Mode(uint16_t ch);
// Set channel input range
void Set_CH_Range_Select(uint8_t ch, uint8_t range);
void ADS8688A_Write_Program_Register(uint8_t Addr, uint8_t data);
void AUTO_RST_Mode(void);
void Get_AUTO_RST_Mode_Data(uint16_t* outputdata, uint8_t chnum);

// Command Register (datasheet P43, Table 6. Command Register Map)
#define ADS8688_CMD_NO_OP      0x0000U
#define ADS8688_CMD_STDBY      0x8200U
#define ADS8688_CMD_PWR_DN     0x8300U
#define ADS8688_CMD_RST        0x8500U
#define ADS8688_CMD_AUTO_RST   0xA000U
#define ADS8688_CMD_MAN_CH_0   0xC000U
#define ADS8688_CMD_MAN_CH_1   0xC400U
#define ADS8688_CMD_MAN_CH_2   0xC800U
#define ADS8688_CMD_MAN_CH_3   0xCC00U
#define ADS8688_CMD_MAN_CH_4   0xD000U
#define ADS8688_CMD_MAN_CH_5   0xD400U
#define ADS8688_CMD_MAN_CH_6   0xD800U
#define ADS8688_CMD_MAN_CH_7   0xDC00U
#define ADS8688_CMD_MAN_AUX    0xE000U

// Backward-compatible command aliases
#define NO_OP      ADS8688_CMD_NO_OP
#define STDBY      ADS8688_CMD_STDBY
#define PWR_DN     ADS8688_CMD_PWR_DN
#define RST        ADS8688_CMD_RST
#define AUTO_RST   ADS8688_CMD_AUTO_RST
#define MAN_Ch_0   ADS8688_CMD_MAN_CH_0
#define MAN_Ch_1   ADS8688_CMD_MAN_CH_1
#define MAN_Ch_2   ADS8688_CMD_MAN_CH_2
#define MAN_Ch_3   ADS8688_CMD_MAN_CH_3
#define MAN_Ch_4   ADS8688_CMD_MAN_CH_4
#define MAN_Ch_5   ADS8688_CMD_MAN_CH_5
#define MAN_Ch_6   ADS8688_CMD_MAN_CH_6
#define MAN_Ch_7   ADS8688_CMD_MAN_CH_7
#define MAN_AUX    ADS8688_CMD_MAN_AUX

/*
 * ADS8688 software SPI / control pins (CubeMX labels)
 * PD0 -> ADS8688_RST
 * PD1 -> ADS8688_CONVST
 * PD2 -> ADS8688_CS
 * PD3 -> ADS8688_SCLK
 * PD4 -> ADS8688_SDI
 * PD5 -> ADS8688_SDO
 */
#define ADS8688_RST_H()      HAL_GPIO_WritePin(ADS8688_RST_GPIO_Port, ADS8688_RST_Pin, GPIO_PIN_SET)
#define ADS8688_RST_L()      HAL_GPIO_WritePin(ADS8688_RST_GPIO_Port, ADS8688_RST_Pin, GPIO_PIN_RESET)
#define ADS8688_CONVST_H()   HAL_GPIO_WritePin(ADS8688_CONVST_GPIO_Port, ADS8688_CONVST_Pin, GPIO_PIN_SET)
#define ADS8688_CONVST_L()   HAL_GPIO_WritePin(ADS8688_CONVST_GPIO_Port, ADS8688_CONVST_Pin, GPIO_PIN_RESET)
#define ADS8688_CS_H()       HAL_GPIO_WritePin(ADS8688_CS_GPIO_Port, ADS8688_CS_Pin, GPIO_PIN_SET)
#define ADS8688_CS_L()       HAL_GPIO_WritePin(ADS8688_CS_GPIO_Port, ADS8688_CS_Pin, GPIO_PIN_RESET)
#define ADS8688_SCLK_H()     HAL_GPIO_WritePin(ADS8688_SCLK_GPIO_Port, ADS8688_SCLK_Pin, GPIO_PIN_SET)
#define ADS8688_SCLK_L()     HAL_GPIO_WritePin(ADS8688_SCLK_GPIO_Port, ADS8688_SCLK_Pin, GPIO_PIN_RESET)
#define ADS8688_SDI_H()      HAL_GPIO_WritePin(ADS8688_SDI_GPIO_Port, ADS8688_SDI_Pin, GPIO_PIN_SET)
#define ADS8688_SDI_L()      HAL_GPIO_WritePin(ADS8688_SDI_GPIO_Port, ADS8688_SDI_Pin, GPIO_PIN_RESET)
#define ADS8688_SDO_READ()   HAL_GPIO_ReadPin(ADS8688_SDO_GPIO_Port, ADS8688_SDO_Pin)

// Backward-compatible pin aliases
#define RST_PD_H   ADS8688_RST_H()
#define RST_PD_L   ADS8688_RST_L()
#define DAISY_IN_H ADS8688_CONVST_H()
#define DAISY_IN_L ADS8688_CONVST_L()
#define nCS_H      ADS8688_CS_H()
#define nCS_L      ADS8688_CS_L()
#define SCLK_H     ADS8688_SCLK_H()
#define SCLK_L     ADS8688_SCLK_L()
#define SDI_H      ADS8688_SDI_H()
#define SDI_L      ADS8688_SDI_L()
#define SDO        ADS8688_SDO_READ()

#ifdef __cplusplus
}
#endif

#endif

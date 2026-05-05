#ifndef _AD9833_H_
#define _AD9833_H_

#include "main.h"


#ifdef __cplusplus
extern "C" {
#endif

#define AD9833_REG_CMD      (0U << 14)
#define AD9833_REG_FREQ0    (1U << 14)
#define AD9833_REG_FREQ1    (2U << 14)
#define AD9833_REG_PHASE0   (6U << 13)
#define AD9833_REG_PHASE1   (7U << 13)

#define AD9833_B28          (1U << 13)
#define AD9833_HLB          (1U << 12)
#define AD9833_FSEL0        (0U << 11)
#define AD9833_FSEL1        (1U << 11)
#define AD9833_PSEL0        (0U << 10)
#define AD9833_PSEL1        (1U << 10)
#define AD9833_PIN_SW       (1U << 9)
#define AD9833_RESET        (1U << 8)
#define AD9833_SLEEP1       (1U << 7)
#define AD9833_SLEEP12      (1U << 6)
#define AD9833_OPBITEN      (1U << 5)
#define AD9833_SIGN_PIB     (1U << 4)
#define AD9833_DIV2         (1U << 3)
#define AD9833_MODE         (1U << 1)

#define AD9833_OUT_SINUS    ((0U << 5) | (0U << 1) | (0U << 3))
#define AD9833_OUT_TRIANGLE ((0U << 5) | (1U << 1) | (0U << 3))
#define AD9833_OUT_MSB      ((1U << 5) | (0U << 1) | (1U << 3))
#define AD9833_OUT_MSB2     ((1U << 5) | (0U << 1) | (0U << 3))

#define AD9833_A_FSYNC_H()  HAL_GPIO_WritePin(AD9833A_FSYNC_GPIO_Port, AD9833A_FSYNC_Pin, GPIO_PIN_SET)
#define AD9833_A_FSYNC_L()  HAL_GPIO_WritePin(AD9833A_FSYNC_GPIO_Port, AD9833A_FSYNC_Pin, GPIO_PIN_RESET)
#define AD9833_A_SCLK_H()   HAL_GPIO_WritePin(AD9833A_SCLK_GPIO_Port, AD9833A_SCLK_Pin, GPIO_PIN_SET)
#define AD9833_A_SCLK_L()   HAL_GPIO_WritePin(AD9833A_SCLK_GPIO_Port, AD9833A_SCLK_Pin, GPIO_PIN_RESET)
#define AD9833_A_SDATA_H()  HAL_GPIO_WritePin(AD9833A_SDATA_GPIO_Port, AD9833A_SDATA_Pin, GPIO_PIN_SET)
#define AD9833_A_SDATA_L()  HAL_GPIO_WritePin(AD9833A_SDATA_GPIO_Port, AD9833A_SDATA_Pin, GPIO_PIN_RESET)

#define AD9833_B_FSYNC_H()  HAL_GPIO_WritePin(AD9833B_FSYNC_GPIO_Port, AD9833B_FSYNC_Pin, GPIO_PIN_SET)
#define AD9833_B_FSYNC_L()  HAL_GPIO_WritePin(AD9833B_FSYNC_GPIO_Port, AD9833B_FSYNC_Pin, GPIO_PIN_RESET)
#define AD9833_B_SCLK_H()   HAL_GPIO_WritePin(AD9833B_SCLK_GPIO_Port, AD9833B_SCLK_Pin, GPIO_PIN_SET)
#define AD9833_B_SCLK_L()   HAL_GPIO_WritePin(AD9833B_SCLK_GPIO_Port, AD9833B_SCLK_Pin, GPIO_PIN_RESET)
#define AD9833_B_SDATA_H()  HAL_GPIO_WritePin(AD9833B_SDATA_GPIO_Port, AD9833B_SDATA_Pin, GPIO_PIN_SET)
#define AD9833_B_SDATA_L()  HAL_GPIO_WritePin(AD9833B_SDATA_GPIO_Port, AD9833B_SDATA_Pin, GPIO_PIN_RESET)

void AD9833_Init(void);
void AD9833_Reset(void);
void AD9833_ClearReset(void);
void AD9833_SetRegisterValue(uint16_t regValue);
void AD9833_SetFrequency(uint16_t reg, float fout, uint16_t type);
void AD9833_SetFrequencyQuick(float fout, uint16_t type);
void AD9833_SetPhase(uint16_t reg, uint16_t val);
void AD9833_Setup(uint32_t freq, uint16_t phase, uint16_t type);
void AD9833_SetWave(uint16_t type);

void adjust_channel_freq(char ch, double freq, char type);
void adjust_channel_phase(char ch, double phase, char type);

void together_freq(uint32_t freq_A, uint32_t freq_B);
void together_phase(double phase_A, double phase_B);
void together_SPI_Write(uint8_t* data_A, uint8_t* data_B, uint8_t bytesNumber);
uint8_t AD9833_SPI_Write(uint8_t* data, uint8_t bytesNumber);

void set_clock(void);

#ifdef __cplusplus
}
#endif

#endif
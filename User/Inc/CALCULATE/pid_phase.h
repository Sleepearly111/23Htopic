#ifndef __PID_PHASE_H
#define __PID_PHASE_H
#include "main.h"


uint8_t get_phaseV(float *vot, uint8_t chnum, uint8_t times);
uint32_t get_deltV(uint8_t times, uint8_t sample_num, uint8_t delay_time);
void PLLPhase_Reset(const float lock_mv[2], const int initial_delay_flag[2], const uint32_t initial_freq_word[4]);
void PLLPhase_Update(uint8_t ch, uint16_t ads_code, int delay_flag[2], uint32_t real_freq_word[4]);


#endif


#ifndef __PID_PHASE_H
#define __PID_PHASE_H
#include "main.h"


uint8_t get_phaseV(float *vot, uint8_t chnum, uint8_t times);
uint32_t get_deltV(uint8_t times, uint8_t sample_num, uint8_t delay_time);


#endif


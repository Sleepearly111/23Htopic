#include "pid_phase.h"
#include "math.h"
#include "usart.h"
#include "ADS8688.h"
#include "stdlib.h"
#include "AD9833.h"
#include "calculate.h"

#define find_range 9
#define find_times 3

double judge1 = 0;
double judge2 = 0;

extern uint32_t Basic_Freq[2];
extern uint16_t Wave_Type[2];

/*
 * This function performs ADS8688 GPIO software-SPI read frames.
 * It must be called from main-loop context only, never from an ISR.
 */
uint8_t get_phaseV(float *vot, uint8_t chnum, uint8_t times)
{
    uint8_t i = 0;
    uint32_t t[2] = {0U, 0U};
    uint16_t v[2] = {0U, 0U};

    if ((vot == 0) || (chnum == 0U) || (chnum > 2U) || (times == 0U)) {
        return 0U;
    }

    if (ADS8688_BeginAccess() == 0U) {
        return 0U;
    }

    for (i = 0U; i < times; i++) {
        HAL_Delay(1);
        Get_AUTO_RST_Mode_Data(v, chnum);
        t[0] += v[0];
        t[1] += v[1];
    }

    t[0] /= times;
    t[1] /= times;

    vot[0] = ADS8688_CodeToMilliVolt((uint16_t)t[0]);
    vot[1] = ADS8688_CodeToMilliVolt((uint16_t)t[1]);

    ADS8688_EndAccess();
    return 1U;
}

/*
 * times: number of slope checks.
 * sample_num: samples averaged for each point.
 * delay_time: delay between the two points.
 * ADS8688 software SPI must stay in main-loop context.
 */
uint32_t get_deltV(uint8_t times, uint8_t sample_num, uint8_t delay_time)
{
    uint16_t i = 0U;
    uint16_t j = 0U;
    uint16_t value = 0U;
    uint32_t error = 0U;
    uint32_t min_err0r = 10000U;
    uint32_t temp;

    if ((times == 0U) || (sample_num == 0U)) {
        return 0U;
    }

    if (ADS8688_BeginAccess() == 0U) {
        return 0U;
    }

    for (j = 0U; j < times; j++) {
        long int first_error = 0;
        long int second_error = 0;

        for (i = 0U; i < sample_num; i++) {
            Get_AUTO_RST_Mode_Data(&value, 1U);
            first_error += value;
        }
        first_error /= sample_num;

        HAL_Delay(delay_time);

        for (i = 0U; i < sample_num; i++) {
            Get_AUTO_RST_Mode_Data(&value, 1U);
            second_error += value;
        }
        second_error /= sample_num;

        temp = (uint32_t)labs(first_error - second_error);

        if (temp < min_err0r) {
            min_err0r = temp;
        }
        error += temp;
    }

    ADS8688_EndAccess();
    return error / times;
}

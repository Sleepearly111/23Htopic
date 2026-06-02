#include "pid_phase.h"
#include "math.h"
#include "usart.h"
#include "ADS8688.h"
#include "stdlib.h"
#include "AD9833.h"
#include "calculate.h"

#define find_range 9
#define find_times 3
#define PLL_PHASE_CH_NUM 2U

double judge1 = 0;
double judge2 = 0;

extern uint32_t Basic_Freq[2];
extern uint16_t Wave_Type[2];

static const float pll_kp = 0.0f;
static const float pll_ki = 0.01f;
static const float pll_alpha = 0.15f;
static const float pll_max_corr_word = 300.0f;
static const float pll_err_dead_mv[PLL_PHASE_CH_NUM] = {5.0f, 5.0f};
static const float pll_sign[PLL_PHASE_CH_NUM] = {1.0f, 1.0f};

static float v_lock_mv[PLL_PHASE_CH_NUM] = {0.0f, 0.0f};
static float v_filt_mv[PLL_PHASE_CH_NUM] = {0.0f, 0.0f};
static float i_term_word[PLL_PHASE_CH_NUM] = {0.0f, 0.0f};
static uint32_t base_freq_word[4] = {0U, 0U, 0U, 0U};

static uint32_t PLLPhase_AddCorrection(uint32_t base_word, int32_t corr_word)
{
    if ((corr_word < 0) && ((uint32_t)(-corr_word) > base_word)) {
        return 0U;
    }

    return (uint32_t)((int32_t)base_word + corr_word);
}

void PLLPhase_Reset(const float lock_mv[2], const uint32_t initial_freq_word[4])
{
    uint8_t ch;

    if ((lock_mv == 0) || (initial_freq_word == 0)) {
        return;
    }

    for (ch = 0U; ch < PLL_PHASE_CH_NUM; ch++) {
        v_lock_mv[ch] = lock_mv[ch];
        v_filt_mv[ch] = lock_mv[ch];
        i_term_word[ch] = 0.0f;
    }

    base_freq_word[0] = initial_freq_word[0];
    base_freq_word[1] = initial_freq_word[1];
    base_freq_word[2] = initial_freq_word[2];
    base_freq_word[3] = initial_freq_word[3];
}

void PLLPhase_Update(uint8_t ch, uint16_t ads_code, uint32_t real_freq_word[4])
{
    float v_now_mv;
    float err_mv;
    int32_t freq_corr_word;
    uint8_t high_idx;

    if ((ch >= PLL_PHASE_CH_NUM) || (real_freq_word == 0)) {
        return;
    }

    v_now_mv = ADS8688_CodeToMilliVolt(ads_code);
    if(ch==0){
        printf("%f mV\r\n",v_now_mv);
    }
    v_filt_mv[ch] += pll_alpha * (v_now_mv - v_filt_mv[ch]);

    err_mv = (v_filt_mv[ch] - v_lock_mv[ch]) * pll_sign[ch];
    if (fabsf(err_mv) < pll_err_dead_mv[ch]) {
        err_mv = 0.0f;
    }

    i_term_word[ch] += pll_ki * err_mv;
    if (i_term_word[ch] > pll_max_corr_word) {
        i_term_word[ch] = pll_max_corr_word;
    }
    if (i_term_word[ch] < -pll_max_corr_word) {
        i_term_word[ch] = -pll_max_corr_word;
    }

    freq_corr_word = (int32_t)i_term_word[ch] + (int32_t)(pll_kp * err_mv);
    high_idx = ch + 2U;

    real_freq_word[ch] = PLLPhase_AddCorrection(base_freq_word[ch], freq_corr_word);
    real_freq_word[high_idx] = PLLPhase_AddCorrection(base_freq_word[high_idx], freq_corr_word);
}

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

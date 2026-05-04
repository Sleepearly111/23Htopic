#ifndef __CALCULATE_H
#define __CALCULATE_H
#include "sys.h"


/*	误差系数		*/

#define k_Amp_1 2097152u  *  0.48f  /  3.3f  
#define	k_Amp_2 2097152u  *  0.43f  /  3.3f  
#define	k_Amp_3 2097152u  *  0.33f  /  3.3f  

u32 test_f(void);
void adjust(u32 f);

/* 找出最小值位置 */
u16 Min_Float(float Mag[], u16 len);
u16 Min_Unsigned(u16 Mag[], u16 len);
/* 找出最大值位置 */
u16 Max_Unsigned(u16 Mag[], u16 len);

/* 在一定范围内找出最大值位置 */
u16 Max_Float_WithinRange(float Data[], u16 Left, u16 Right);

/* 通过FFT 计算各个频率分量幅值 */
void CalculateAmplitude_By_FFT(float *Am_Pointer, u16 *SampleData_Pointer);

/*	找众数		*/
u16 Most_Unsigned(u16 Mag[], u16 len);

/*	找最大值和第二大值索引	*/
void Max_SecondMax_Index(float *Mag, u16 index[], u16 ignore_DC, u16 len);

/*	判断波形及基频		*/
void Demultiplex(float Mag[], u16 Wave_Type[], u32 Basic_Freq[], u16 len, u32 disting_freq);


/*  一阶滞后滤波*/
//一般先均值
#define LPF_coff 0.4
#define LPxF_coff 0.6
#define LPF(_n1_,_n2_) (_n1_*LPF_coff+_n2_*LPFx_coff)
/*
for(i=0;i<...)
{
a[i]=LPF(a[i],a[i+1]);

}

*/


#endif



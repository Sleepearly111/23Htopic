## 1. 执行1024点FFT并求幅值谱

```c
arm_cfft_f32(&arm_cfft_sR_f32_len1024 , fft_inputbuf1 , 0 , 1);//1024点FFT
arm_cmplx_mag_f32(fft_inputbuf1,Amplitude_Data1,FFT_LENGTH/2); //把运算结果求得幅值
```

### 第一句执行1024点复数FFT

参数含义大致是：

```C
arm_cfft_f32(FFT配置结构体, 输入输出数组, 是否逆变换, 是否按位反转);
```

这里：

`arm_cfft_sR_f32_len1024`表示1024点FFT配置。
 `fft_inputbuf1`既是输入，也是输出。FFT结果会覆盖原数组。
 `0`表示正向FFT。
 `1`表示启用bit reversal，得到正常顺序的频谱。

### 第二句把复数频谱变成幅值谱

```
void arm_cmplx_mag_f32(输入复数数组的指针,输出实数模长数组的指针,需要计算的复数个数)
```

FFT输出本来是：

```
实部+j虚部  (“实部、虚部、实部、虚部...” 的实部虚部交错存储方式)
```

求幅值后变成：

```
sqrt(实部²+虚部²)
```

结果存在`Amplitude_Data1[]`里。数组长度只取`FFT_LENGTH/2`，也就是512个点，因为实数信号的FFT正负频率对称，只需要看前半部分。



## 2. 根据频谱分离出两路信号信息

```
Demultiplex(Amplitude_Data1, Wave_Type, Basic_Freq, FFT_LENGTH/2, 640000);//分离出两路信号信息
```

输入：

`Amplitude_Data1`：FFT幅值谱。
 `FFT_LENGTH/2`：只分析512个正频率点。
 `640000`：程序认为当前采样率是640000Hz。

输出：

`Wave_Type[0]`、`Wave_Type[1]`：识别出的两路波形类型。代码注释里写过：`0`表示正弦，`1`表示三角。
 `Basic_Freq[0]`、`Basic_Freq[1]`：识别出的两路基波频率。
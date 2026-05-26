# 本项目 ADC 使用报告

生成日期：2026-05-24  
整理范围：`test0.ioc`、`Core/Src/adc.c`、`Core/Inc/adc.h`、`Core/Src/dma.c`、`Core/Src/tim.c`、`Core/Src/main.c`、`User/Src/ADS8688.c`、`User/Src/CALCULATE/pid_phase.c` 等现有代码。  
说明：本文只整理当前项目实现，没有修改任何源码逻辑。

## 1. 总体结论

本项目里“ADC”相关数据来源有两套：

| 数据来源 | 所属器件 | 输入通道 | 采样方式 | 主要用途 |
| --- | --- | --- | --- | --- |
| ADC1 | STM32F407 内部 ADC | `PB1 / ADC1_IN9` | `TIM3_TRGO` 外部触发 + DMA 批量采样 | 输入信号采样，之后做 1024 点 FFT、波形/频率分离、幅值存在性检测 |
| ADC2 | STM32F407 内部 ADC | `PC0 / ADC2_IN10` | 软件触发，轮询读取 | 提供单次采样和平均采样函数，目前主流程未直接调用 |
| ADS8688 | 外部 ADC 芯片 | CH0、CH1 | GPIO 模拟 SPI，自动扫描模式 | 读取锁相检测模块两路电压，用于相位/频率反馈调节 |

核心业务链路是：`ADC1 + TIM3 + DMA` 采集输入波形，CMSIS-DSP 做 FFT；`ADS8688` 周期性读取锁相检测电压，主循环根据电压变化调节 AD9833 输出。

## 2. CubeMX / .ioc 配置位置

项目的 CubeMX 配置文件是 `test0.ioc`。

### 2.1 ADC1 配置

配置位置：`test0.ioc:2-8`

| 配置项 | 当前值 | 作用 |
| --- | --- | --- |
| 通道 | `ADC_CHANNEL_9` | 使用 ADC1 的 IN9 通道，对应 `PB1` |
| Rank | `1` | 规则组只有 1 个转换通道 |
| 采样时间 | `ADC_SAMPLETIME_3CYCLES` | 较短采样时间，适合高速采样 |
| 外部触发源 | `ADC_EXTERNALTRIGCONV_T3_TRGO` | 由 TIM3 的 TRGO 更新事件触发采样 |
| Master | `ADC1.master=1` | CubeMX 记录 ADC1 主配置 |

引脚配置位置：`test0.ioc:130`，`PB1.Signal=ADCx_IN9`。

### 2.2 ADC2 配置

配置位置：`test0.ioc:9-13`

| 配置项 | 当前值 | 作用 |
| --- | --- | --- |
| 通道 | `ADC_CHANNEL_10` | 使用 ADC2 的 IN10 通道，对应 `PC0` |
| Rank | `1` | 规则组只有 1 个转换通道 |
| 采样时间 | `ADC_SAMPLETIME_480CYCLES` | 较长采样时间，偏向稳定单点读取 |
| 触发方式 | 软件触发 | 由代码调用 `HAL_ADC_Start()` 开始转换 |

引脚配置位置：`test0.ioc:147`，`PC0.Signal=ADCx_IN10`。

### 2.3 ADC1 DMA 配置

配置位置：`test0.ioc:17-27`

| 配置项 | 当前值 | 作用 |
| --- | --- | --- |
| DMA 实例 | `DMA2_Stream0` | ADC1 对应的 DMA 数据搬运通道 |
| Channel | `DMA_CHANNEL_0` | 在 `adc.c` 中具体配置 |
| 方向 | `DMA_PERIPH_TO_MEMORY` | 从 ADC 数据寄存器搬运到内存数组 |
| 外设地址递增 | `DMA_PINC_DISABLE` | ADC 数据寄存器地址固定 |
| 内存地址递增 | `DMA_MINC_ENABLE` | 每次采样写入数组下一个元素 |
| 外设/内存数据宽度 | `HALFWORD` | ADC 12 位结果用 `uint16_t` 保存 |
| 模式 | `DMA_NORMAL` | 一次采满后停止，需要下次重新启动 |
| 优先级 | `DMA_PRIORITY_HIGH` | 保证采样搬运优先级较高 |

DMA 中断配置位置：`test0.ioc:86`，启用了 `DMA2_Stream0_IRQn`。

### 2.4 TIM3 与 TIM7

| 定时器 | 配置位置 | 当前作用 |
| --- | --- | --- |
| TIM3 | `test0.ioc:307` | `TIM_TRGO_UPDATE`，作为 ADC1 的外部触发源 |
| TIM7 | `test0.ioc:310-311` | `Prescaler=8400-1`，`Period=2000-1`，用于约 200 ms 周期任务 |

时钟相关配置：`test0.ioc:263` 显示 APB1 定时器时钟为 84 MHz；`test0.ioc:265` 显示 APB2 为 84 MHz；`test0.ioc:286` 显示系统时钟为 168 MHz。

## 3. STM32 内部 ADC 初始化代码

初始化代码集中在 `Core/Src/adc.c`，函数声明在 `Core/Inc/adc.h`。

### 3.1 ADC1 初始化

函数位置：`Core/Src/adc.c:36`

关键配置：

| 代码配置 | 当前值 | 含义 |
| --- | --- | --- |
| `hadc1.Instance` | `ADC1` | 使用 ADC1 |
| `ClockPrescaler` | `ADC_CLOCK_SYNC_PCLK_DIV4` | ADC 时钟来自 APB2，经 4 分频 |
| `Resolution` | `ADC_RESOLUTION_12B` | 12 位转换，结果范围 0-4095 |
| `ScanConvMode` | `DISABLE` | 不扫描多通道 |
| `ContinuousConvMode` | `DISABLE` | 不连续自由运行，由外部触发决定采样点 |
| `ExternalTrigConvEdge` | `ADC_EXTERNALTRIGCONVEDGE_RISING` | TIM3 TRGO 上升沿触发 |
| `ExternalTrigConv` | `ADC_EXTERNALTRIGCONV_T3_TRGO` | 触发源为 TIM3 TRGO |
| `DataAlign` | `ADC_DATAALIGN_RIGHT` | 结果右对齐 |
| `NbrOfConversion` | `1` | 规则序列只有 1 个通道 |
| `DMAContinuousRequests` | `DISABLE` | DMA 非连续请求，配合普通模式一次采集 |
| `EOCSelection` | `ADC_EOC_SINGLE_CONV` | 单次转换结束标志 |

通道配置位置：`Core/Src/adc.c:70-72`  
当前为 `ADC_CHANNEL_9`，Rank 1，采样时间 `ADC_SAMPLETIME_3CYCLES`。

### 3.2 ADC2 初始化

函数位置：`Core/Src/adc.c:83`

关键配置：

| 代码配置 | 当前值 | 含义 |
| --- | --- | --- |
| `hadc2.Instance` | `ADC2` | 使用 ADC2 |
| `ClockPrescaler` | `ADC_CLOCK_SYNC_PCLK_DIV4` | 与 ADC1 一样，经 APB2/4 |
| `Resolution` | `ADC_RESOLUTION_12B` | 12 位转换 |
| `ScanConvMode` | `DISABLE` | 单通道 |
| `ContinuousConvMode` | `DISABLE` | 非连续转换 |
| `ExternalTrigConvEdge` | `ADC_EXTERNALTRIGCONVEDGE_NONE` | 不使用外部触发边沿 |
| `ExternalTrigConv` | `ADC_SOFTWARE_START` | 软件启动 |
| `DMAContinuousRequests` | `DISABLE` | 不使用 DMA |

通道配置位置：`Core/Src/adc.c:117-119`  
当前为 `ADC_CHANNEL_10`，Rank 1，采样时间 `ADC_SAMPLETIME_480CYCLES`。

## 4. ADC GPIO 与底层 MSP 配置

ADC 的 GPIO 和 DMA 底层初始化不在 `Core/Src/gpio.c` 里，而是在 `Core/Src/adc.c` 的 `HAL_ADC_MspInit()` 中。

函数位置：`Core/Src/adc.c:130`

### 4.1 ADC1 MSP

配置位置：`Core/Src/adc.c:134-170`

| 配置项 | 当前值 | 作用 |
| --- | --- | --- |
| ADC 时钟 | `__HAL_RCC_ADC1_CLK_ENABLE()` | 打开 ADC1 外设时钟 |
| GPIO 时钟 | `__HAL_RCC_GPIOB_CLK_ENABLE()` | 打开 GPIOB 时钟 |
| 引脚 | `PB1` | ADC1_IN9 |
| GPIO 模式 | `GPIO_MODE_ANALOG` | 模拟输入，关闭数字输入输出逻辑 |
| Pull | `GPIO_NOPULL` | 无上拉下拉，避免影响模拟电压 |
| DMA | `DMA2_Stream0 / DMA_CHANNEL_0` | 将 ADC1 数据搬到内存 |

### 4.2 ADC2 MSP

配置位置：`Core/Src/adc.c:174-191`

| 配置项 | 当前值 | 作用 |
| --- | --- | --- |
| ADC 时钟 | `__HAL_RCC_ADC2_CLK_ENABLE()` | 打开 ADC2 外设时钟 |
| GPIO 时钟 | `__HAL_RCC_GPIOC_CLK_ENABLE()` | 打开 GPIOC 时钟 |
| 引脚 | `PC0` | ADC2_IN10 |
| GPIO 模式 | `GPIO_MODE_ANALOG` | 模拟输入 |
| Pull | `GPIO_NOPULL` | 无上拉下拉 |

## 5. ADC1 DMA 采样链路

### 5.1 缓冲区与标志位

定义位置：

- `Core/Src/adc.c:24`：`ADC1_DMA_Size = 6000`
- `Core/Src/adc.c:26`：`uint16_t ADC1_ConvertedValue[ADC1_DMA_Size]`
- `Core/Src/adc.c:28`：`volatile uint8_t adc1_dma_finish_flag`
- `Core/Inc/adc.h:47-54`：对外声明缓冲区、完成标志和函数接口

含义：

- `ADC1_ConvertedValue[]` 是 ADC1 DMA 采样结果数组。
- 最大采样点数为 6000。
- 每个采样值是 12 位 ADC 结果，用 `uint16_t` 保存，范围理论上为 0-4095。
- `adc1_dma_finish_flag` 在 DMA 转换完成回调里置 1。

### 5.2 DMA 初始化

DMA 控制器初始化位置：`Core/Src/dma.c:39`

`MX_DMA_Init()` 做了两件事：

1. `__HAL_RCC_DMA2_CLK_ENABLE()`：打开 DMA2 时钟。
2. 配置并使能 `DMA2_Stream0_IRQn`，优先级为 0。

中断服务函数位置：`Core/Src/stm32f4xx_it.c:291`

```c
void DMA2_Stream0_IRQHandler(void)
{
  HAL_DMA_IRQHandler(&hdma_adc1);
}
```

DMA 中断进入 HAL 后，会触发 ADC 的转换完成/半完成/错误回调。

### 5.3 启动采样函数：`ADC_DMA_Trig()`

函数位置：`Core/Src/adc.c:306`

调用形式：

```c
ADC_DMA_Trig(ADC1_DMA_Size);
```

执行流程：

1. 检查 `Size`，如果为 0 或大于 `ADC1_DMA_Size`，直接返回。
2. 清零 `adc1_dma_finish_flag`。
3. 调用 `HAL_ADC_Stop_DMA(&hadc1)` 停止上一轮 ADC DMA。
4. 禁用 DMA，清除 DMA 完成、半完成、错误、FIFO 等标志。
5. 清除 ADC 的 `EOC` 和 `OVR` 标志。
6. 调用 `HAL_ADC_Start_DMA(&hadc1, (uint32_t *)ADC1_ConvertedValue, Size)` 重新启动本轮采样。

这说明 ADC1 采样是“一轮一轮触发”的，不是一直循环 DMA。由于 DMA 模式是 `DMA_NORMAL`，每次采满后需要再次调用 `ADC_DMA_Trig()`。

### 5.4 完成回调

转换完成回调位置：`Core/Src/adc.c:341`

`HAL_ADC_ConvCpltCallback()` 判断是 ADC1 后，将 `adc1_dma_finish_flag` 置 1。当前实现中回调只置标志位，不在中断里做复杂运算。

半传输回调位置：`Core/Src/adc.c:359`  
目前为空，预留给以后连续采样、双缓冲等场景。

错误回调位置：`Core/Src/adc.c:373`  
如果 ADC1 发生错误，则停止 ADC1 DMA。

## 6. TIM3 如何决定 ADC1 采样率

ADC1 本身不开连续转换，而是等待 `TIM3_TRGO` 触发。因此实际采样率由 TIM3 更新事件频率决定。

### 6.1 TIM3 基础配置

初始化位置：`Core/Src/tim.c` 的 `MX_TIM3_Init()`。CubeMX 中 TIM3 的 Master Output Trigger 为 `TIM_TRGO_UPDATE`，见 `test0.ioc:307`。

### 6.2 运行时重配置：`TIM3_Config()`

函数位置：`Core/Src/tim.c:174`

`TIM3_Config(uint32_t Fre)` 根据目标频率 `Fre` 计算 Prescaler 和 Period：

1. 通过 `TIM_GetAPB1TimerClock()` 获取 APB1 定时器时钟。
2. 逐步增大分频系数，保证 ARR 不超过 65535。
3. 设置 TIM3 的 Prescaler、Period、TRGO 为 Update。
4. 清零计数器并启动 TIM3。

启动时调用位置：`Core/Src/main.c:188`

```c
TIM3_Config(100000);
```

此时 ADC1 默认由 TIM3 以约 100 kHz 触发。

在波形识别前，`adjust(10000)` 会调用 `TIM3_Config(f * 64)`，位置：

- `User/Src/CALCULATE/calculate.c:55`
- `User/Src/CALCULATE/calculate.c:71`

当 `f = 10000` 时，目标采样率为 `10000 * 64 = 640000 Hz`。主流程的 `Demultiplex(..., 640000)` 也使用了 640 kHz 作为 FFT 频率换算依据，见 `Core/Src/main.c:578`。

## 7. ADC1 在主流程中的调用与作用

### 7.1 启动初始化

初始化顺序位置：`Core/Src/main.c:179-181`

```c
MX_DMA_Init();
MX_ADC1_Init();
MX_ADC2_Init();
```

注意这里先初始化 DMA，再初始化 ADC。ADC1 的 MSP 初始化里会配置 `hdma_adc1` 并通过 `__HAL_LINKDMA()` 关联到 `hadc1`。

### 7.2 KEY0 触发的“采样 + FFT + 分离”

主流程位置：`Core/Src/main.c:561-578`

当 `key == 2` 时，系统执行核心功能：

1. `adjust(10000)`：将 TIM3 采样触发频率设置到约 640 kHz。
2. `ADC_DMA_Trig(ADC1_DMA_Size)`：启动 ADC1 DMA，采集最多 6000 点。
3. `HAL_Delay(30)`：等待采样完成。
4. 将 `ADC1_ConvertedValue[]` 前 1024 点复制到 `ADC1_value[]`。
5. 将 1024 点 ADC 数据填入复数 FFT 输入数组 `fft_inputbuf1[]`，虚部置 0。
6. 调用 `arm_cfft_f32()` 做 1024 点 FFT。
7. 调用 `arm_cmplx_mag_f32()` 得到频谱幅值 `Amplitude_Data1[]`。
8. 调用 `Demultiplex()` 分离两路信号的波形类型和基频。

相关缓冲区定义位置：`Core/Src/main.c:61-69`

| 变量 | 作用 |
| --- | --- |
| `FFT_LENGTH = 1024` | FFT 点数 |
| `ADC_SAMPLING_NUM = 1024` | 本次分析使用的 ADC 点数 |
| `ADC1_value[1024]` | 从 DMA 大缓冲中截取的 1024 点 |
| `fft_inputbuf1[FFT_LENGTH * 2]` | CMSIS 复数 FFT 输入，实部/虚部交替存储 |
| `Amplitude_Data1[512]` | FFT 幅值结果 |

### 7.3 自动调节过程中的周期采样

持续调节流程位置：`Core/Src/main.c:241` 与 `Core/Src/main.c:371-382`

当 `flag3 == 1` 且允许自动调节时，主循环会周期性调用：

```c
ADC_DMA_Trig(ADC1_DMA_Size);
```

之后继续取 `ADC1_ConvertedValue[]` 前 1024 点做 FFT，用于判断 A、B 两路输入信号是否仍然存在：

- `Amplitude_Data1[Basic_Freq[0] / 625] < 200000`：认为 A 路幅值不足。
- `Amplitude_Data1[Basic_Freq[1] / 625] < 200000`：认为 B 路幅值不足。

也就是说，ADC1 的作用不是直接控制输出，而是负责“看输入信号还在不在、频谱幅值是否够大、基频位置在哪里”。

## 8. ADC2 单点采样接口

ADC2 的用户接口定义在 `Core/Src/adc.c`。

### 8.1 `Get_Adc()`

函数位置：`Core/Src/adc.c:244`

调用形式：

```c
uint16_t value = Get_Adc(ADC_CHANNEL_10);
```

执行流程：

1. 配置 `hadc2` 的目标通道。
2. 设置采样时间为 `ADC_SAMPLETIME_480CYCLES`。
3. `HAL_ADC_Start(&hadc2)` 启动转换。
4. `HAL_ADC_PollForConversion(&hadc2, 10)` 最多等待 10 ms。
5. `HAL_ADC_GetValue(&hadc2)` 读取 12 位转换结果。
6. `HAL_ADC_Stop(&hadc2)` 停止 ADC2。

返回值范围理论上为 0-4095。若等待超时，函数停止 ADC2 并返回 0。

### 8.2 `Get_Adc_Average()`

函数位置：`Core/Src/adc.c:282`

调用形式：

```c
uint16_t avg = Get_Adc_Average(ADC_CHANNEL_10, 10);
```

作用：多次调用 `Get_Adc()`，每次间隔 5 ms，然后返回平均值。`times == 0` 时直接返回 0。

当前搜索结果显示，项目主流程中还没有直接调用 `Get_Adc()` 或 `Get_Adc_Average()`；它们更像是给 ADC2 预留的单点采样工具函数。

## 9. 外部 ADC：ADS8688 的配置与调用

项目还使用了外部 ADC 芯片 ADS8688。它不是 STM32 片内 ADC，但在业务上承担了“锁相检测电压采样”的 ADC 功能。

### 9.1 GPIO 引脚

引脚宏定义位置：`Core/Inc/main.h:82-93`

| ADS8688 信号 | MCU 引脚 | 方向 |
| --- | --- | --- |
| `ADS8688_RST` | PD0 | 输出 |
| `ADS8688_CONVST` | PD1 | 输出 |
| `ADS8688_CS` | PD2 | 输出 |
| `ADS8688_SCLK` | PD3 | 输出 |
| `ADS8688_SDI` | PD4 | 输出 |
| `ADS8688_SDO` | PD5 | 输入 |

GPIO 初始化位置：

- 输出初始电平：`Core/Src/gpio.c:64-65`
- 输出引脚模式：`Core/Src/gpio.c:93-100`
- SDO 输入模式：`Core/Src/gpio.c:109-113`

ADS8688 的 GPIO 操作宏定义在 `User/Inc/ADS8688.h:59-89`。当前项目使用 GPIO 翻转模拟 SPI，并没有启用 STM32 的硬件 SPI 外设。

### 9.2 ADS8688 初始化

函数位置：`User/Src/ADS8688.c:10`

`ads8688_set()` 做了以下配置：

1. 拉高复位/掉电控制脚 `RST_PD_H`。
2. 拉低 `DAISY_IN_L`。
3. 调用 `ADS8688A_INIT()`，软件复位并读取寄存器确认。
4. 写程序寄存器 `0x02 = 0xFC`，使未使用通道进入低功耗。
5. 写程序寄存器 `0x01 = 0x03`，使能 CH0、CH1。
6. 设置 CH0、CH1 输入范围寄存器：
   - `Set_CH_Range_Select(0x05, 0x01)`
   - `Set_CH_Range_Select(0x06, 0x01)`
7. 调用 `AUTO_RST_Mode()` 进入自动扫描模式。

补充说明：`User/Inc/ADS8688.h` 中的注释示例写明范围码 `0x01` 对应 `+-1.25*Vref`；而 `ADS8688.c` 中对应注释写法与此不完全一致。后续若要严格确认满量程，应以 ADS8688 数据手册和最终硬件设计为准。

ADS8688 在主程序中初始化的位置：`Core/Src/main.c:190`

```c
ads8688_set();
```

### 9.3 自动扫描读取

函数位置：`User/Src/ADS8688.c:105`

调用形式：

```c
Get_AUTO_RST_Mode_Data(v_suoxiang, 2);
```

函数按 `chnum` 次循环读取数据。每个通道读取流程为：

1. `nCS_L` 片选拉低。
2. 发送两个 `0x00`。
3. 读取高 8 位和低 8 位。
4. `nCS_H` 片选拉高。
5. 合成为 `uint16_t`：`(datah << 8) | datal`。

## 10. ADS8688 在锁相反馈中的作用

### 10.1 TIM7 周期读取锁相电压

变量定义位置：`Core/Src/tim.c:30`

```c
uint16_t v_suoxiang[2];
```

回调位置：`Core/Src/tim.c:263-275`

TIM7 周期到达时：

1. 若 `flag_200ms == 0`，置 `flag_200ms = 1`。
2. 若 `flag_90[0] == 1 && flag_90[1] == 1`，调用 `Get_AUTO_RST_Mode_Data(v_suoxiang, 2)` 读取两路锁相检测电压。

TIM7 的 CubeMX 配置为 `Prescaler=8400-1`、`Period=2000-1`。在 APB1 定时器时钟 84 MHz 下，约每 200 ms 进入一次周期回调。

### 10.2 主循环中使用锁相电压

主循环使用位置：

- `Core/Src/main.c:103-104`：声明 `flag_200ms` 和外部变量 `v_suoxiang`
- `Core/Src/main.c:244-301`：每 200 ms 根据 `v_suoxiang[0]`、`v_suoxiang[1]` 计算电压变化并调节

转换公式：

```c
temp1 = ((float)v_suoxiang[n] - 32767.0f) / 32767.0f * 5120.0f;
```

含义：将 ADS8688 的 16 位输出码转换为以 0 为中心的电压量，量纲在代码语义上更接近 mV，满量程按 `+-5120` 处理。

### 10.3 `get_phaseV()`

函数位置：`User/Src/CALCULATE/pid_phase.c:26`

作用：读取 ADS8688 多次并求平均，用于获得锁相检测电压。

流程：

1. 循环 `times` 次。
2. 每次延时 1 ms。
3. 调用 `Get_AUTO_RST_Mode_Data(v, chnum)`。
4. 累加 CH0、CH1 并求平均。
5. 使用同样的公式转换为电压：

```c
vot[n] = ((avg - 32767.0f) / 32767.0f * 5120.0f);
```

调用位置：

- `Core/Src/main.c:447`：初始相位扫描期间读取锁相检测电压。
- `Core/Src/main.c:591`：波形识别完成后读取旧电压基准。

## 11. 完整运行时调用链

### 11.1 上电初始化链路

位置：`Core/Src/main.c:179-190`

```text
MX_GPIO_Init()
MX_DMA_Init()
MX_ADC1_Init()
MX_ADC2_Init()
MX_USART1_UART_Init()
MX_USART2_UART_Init()
MX_TIM3_Init()
MX_TIM7_Init()
TIM3_Config(100000)
HAL_TIM_Base_Start_IT(&htim7)
ads8688_set()
AD9833_Init()
```

结果：

- ADC1、ADC2 外设完成初始化。
- ADC1 的 DMA 和中断准备好。
- TIM3 开始输出 TRGO，作为 ADC1 采样节拍。
- TIM7 开始 200 ms 周期中断。
- ADS8688 进入 CH0/CH1 自动扫描模式。

### 11.2 KEY0 触发波形识别链路

位置：`Core/Src/main.c:561-591`

```text
KEY0 -> key == 2
adjust(10000)
  -> TIM3_Config(640000)
ADC_DMA_Trig(6000)
等待
取前 1024 点 ADC1 数据
arm_cfft_f32()
arm_cmplx_mag_f32()
Demultiplex()
根据识别结果设置 AD9833
get_phaseV()
进入后续自动调节状态
```

ADC1 在此链路中负责提供 FFT 原始采样数据。

### 11.3 自动调节链路

位置：`Core/Src/main.c:241-447`

```text
flag3 == 1 且允许自动调节
周期性 ADC_DMA_Trig(6000)
取前 1024 点做 FFT
检测 A/B 频点幅值是否足够
每 200 ms 使用 ADS8688 的 v_suoxiang[0..1]
根据电压变化调整 delay_flag / real_freq_word / 相位
```

ADC1 用于频谱幅值监测，ADS8688 用于锁相反馈电压监测。

## 12. 关键参数汇总

| 参数 | 当前值 | 位置 | 说明 |
| --- | --- | --- | --- |
| MCU | STM32F407ZGT6 | `test0.ioc` | F4 系列 |
| 系统时钟 | 168 MHz | `test0.ioc:286`，`Core/Src/main.c:730` | PLL 输出 |
| APB2 时钟 | 84 MHz | `test0.ioc:265` | ADC1/ADC2 所在总线 |
| ADC 时钟分频 | APB2 / 4 | `Core/Src/adc.c:52`、`Core/Src/adc.c:99` | 约 21 MHz |
| ADC1 通道 | ADC1_IN9 / PB1 | `Core/Src/adc.c:70` | 输入信号采样 |
| ADC1 采样时间 | 3 cycles | `Core/Src/adc.c:72` | 高速采样 |
| ADC1 触发源 | TIM3_TRGO | `Core/Src/adc.c:58` | 由 TIM3 控制采样率 |
| ADC1 DMA 缓冲长度 | 6000 | `Core/Src/adc.c:24` | DMA 最大采样点数 |
| FFT 使用点数 | 1024 | `Core/Src/main.c:61` | 只使用 DMA 缓冲前 1024 点 |
| ADC2 通道 | ADC2_IN10 / PC0 | `Core/Src/adc.c:117` | 软件单点采样 |
| ADC2 采样时间 | 480 cycles | `Core/Src/adc.c:119` | 稳定单点采样 |
| ADS8688 通道 | CH0、CH1 | `User/Src/ADS8688.c:10` | 锁相检测电压 |
| TIM7 周期 | 约 200 ms | `test0.ioc:310-311` | 锁相反馈节拍 |

## 13. 使用与维护注意点

1. ADC1 依赖 TIM3 触发。如果 TIM3 未启动或频率配置不正确，`HAL_ADC_Start_DMA()` 只是武装 ADC 和 DMA，不会产生期望采样点。
2. ADC1 DMA 是 `DMA_NORMAL`，不是循环模式；每轮采集完成后必须再次调用 `ADC_DMA_Trig()`。
3. 当前 DMA 缓冲区为 6000 点，但 FFT 只取前 1024 点。6000 点更多用于保证采样窗口长度或后续扩展。
4. `adc1_dma_finish_flag` 已在完成回调中置位，但主流程目前主要用 `HAL_Delay()` 等待采样完成，没有显式等待该标志。
5. 如果 TIM3 采样率为 640 kHz，采满 6000 点理论上约需 9.375 ms；使用固定延时读取数据时，应确保延时覆盖当前采样率下的完整采样时间。
6. ADC2 的 `Get_Adc()` 可以传入任意 `ADC_CHANNEL_x`，但当前硬件/初始化只明确配置了 `PC0 / ADC2_IN10`。
7. ADS8688 的量程码和电压换算应与硬件输入范围保持一致；当前代码按 `+-5120` 进行换算，后续标定时需要确认 Vref 和输入范围码。
8. ADS8688 使用 GPIO 模拟 SPI，读写时序完全由软件延时和 GPIO 翻转决定，速度和稳定性受 CPU 执行时序影响。

## 14. 一句话概括

本项目中，STM32 内部 `ADC1` 是高速波形采样入口，负责给 FFT 和波形识别提供数据；`ADC2` 是预留/辅助的单点采样接口；外部 `ADS8688` 是锁相检测电压采样入口，负责给相位和频率反馈调节提供低速电压数据。

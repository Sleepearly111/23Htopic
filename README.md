# 信号分离装置（2023 全国大学生电子设计竞赛 E 题）

## 一、项目概述

本系统接收两路未知信号 A、B 经加法器混合后的信号 **C = A + B**，通过 FFT 频谱分析分离出 A、B 各自的波形类型（正弦/三角）和频率，再用两片 AD9833 DDS 芯片重建出 A'、B'。最后通过 AD630 锁相放大器检测 A' 与 A 的相位差，PID 闭环微调 DDS 输出，使重建信号与原始信号稳定同频同相。

```
┌─────────┐    ┌──────┐    ┌──────────┐    ┌──────────┐    ┌─────────┐
│ 信号源   │──→│ 加法器 │──→│ ADS8688  │──→│ STM32F407│──→│ AD9833A │──→ A'
│ A + B   │    │ C=A+B │    │  ADC采样  │    │ FFT+PID  │    │ AD9833B │──→ B'
└─────────┘    └──────┘    └──────────┘    └──────────┘    └─────────┘
                                                    │
                                              ┌─────┴─────┐
                                              │  AD630    │ ← 锁相反馈
                                              │  锁相放大器 │
                                              └───────────┘
```

---

## 二、硬件清单与对应代码

| 硬件芯片 | 数量 | 功能 | 控制方式 | 对应代码文件 |
|----------|------|------|----------|-------------|
| **STM32F407VGT6** | 1 | 主控 MCU，168MHz | — | 全部 `.c/.h` |
| **ADS8688** | 1 | 16bit ADC，采样混合信号 C | 软件 SPI（GPIO 模拟） | [ADS8688.h](User/Inc/ADS8688.h)、[ADS8688.c](User/Src/ADS8688.c) |
| **AD9833** | 2 | DDS 波形发生器，输出 A'、B' | 软件 SPI（GPIO 模拟） | [AD9833.h](User/Inc/AD9833.h)、[AD9833.c](User/Src/AD9833.c) |
| **AD630** | 1 | 锁相放大器，检测相位差 | 纯模拟芯片，无需代码 | [pid_phase.h](User/Inc/CALCULATE/pid_phase.h)、[pid_phase.c](User/Src/CALCULATE/pid_phase.c) |
| **串口屏** | 1 | 显示频率/波形/状态 | USART1 | [main.c](Core/Src/main.c) 中 `printf` 指令 |
| **按键+LED** | 2+2 | KEY0/KEY1 + LED0/LED1 | GPIO | [gpio.h](Core/Inc/gpio.h)、[gpio.c](Core/Src/gpio.c) |

**只需烧录 STM32F407 一个芯片**。其他芯片（AD9833、ADS8688、串口屏）断电即忘，每次上电后由 STM32 通过 SPI/UART 重新配置。

---

## 三、文件结构

```
test0/
├── Core/                          # STM32CubeMX 自动生成的外设驱动
│   ├── Inc/
│   │   ├── main.h                 # 引脚定义（LED、按键、SPI 片选等）
│   │   ├── adc.h / dma.h          # ADC1 + DMA 配置
│   │   ├── tim.h                  # TIM3(ADC触发) + TIM7(200ms定时)
│   │   ├── usart.h                # USART1(串口屏) + USART2(调试printf)
│   │   └── stm32f4xx_hal_conf.h   # HAL 库模块开关（ADC/TIM/UART...）
│   └── Src/
│       ├── main.c                 # ★ 主程序：控制流程、FFT调用、DDS配置
│       ├── adc.c / dma.c          # ADC DMA 采样实现
│       ├── tim.c                  # 定时器中断（200ms 反馈触发）
│       └── usart.c                # 串口中断接收（串口屏命令）
│
├── User/                          # ★ 用户编写的核心算法与外设驱动
│   ├── Inc/
│   │   ├── AD9833.h               # DDS 芯片寄存器定义与 API 声明
│   │   ├── ADS8688.h              # ADC 芯片命令定义与 API 声明
│   │   └── CALCULATE/
│   │       ├── calculate.h        # FFT 分析、频谱分离函数声明
│   │       ├── pid_phase.h        # PID 锁相算法与 AD630 窗口测量声明
│   │       └── windowfunction.h   # FFT 窗函数库声明
│   └── Src/
│       ├── AD9833.c               # DDS 驱动实现（频率/相位/波形设置）
│       ├── ADS8688.c              # ADC 驱动实现（自动扫描 CH0+CH1）
│       └── CALCULATE/
│           ├── calculate.c        # 频谱分析：找峰、波形识别、Demultiplex()
│           ├── pid_phase.c        # PID 锁相：窗口测量、锁定判断、频率微调
│           └── windowfunction.c   # 窗函数：矩形/三角/Hanning/Blackman/Flattop
│
├── Drivers/                       # STM32 官方库（无需修改）
│   ├── CMSIS/                     # ARM Cortex-M4 核心支持 + DSP 库头文件
│   └── STM32F4xx_HAL_Driver/      # HAL 硬件抽象层
│
├── Middlewares/ST/ARM/DSP/        # CMSIS-DSP 预编译库
│   └── Lib/libarm_cortexM4lf_math.a   # FFT 函数 arm_cfft_f32() 的实现
│
├── CMakeLists.txt                 # 顶层 CMake 构建脚本
├── cmake/stm32cubemx/CMakeLists.txt   # CubeMX 自动生成的 HAL 库构建脚本
├── cmake/gcc-arm-none-eabi.cmake       # ARM GCC 交叉编译工具链配置
├── STM32F407XX_FLASH.ld           # 链接脚本（Flash/RAM 布局）
├── startup_stm32f407xx.s          # 启动汇编文件
├── openocd.cfg                    # OpenOCD ST-Link 烧录配置
└── .vscode/                       # VSCode 配置
    ├── c_cpp_properties.json      # IntelliSense 头文件路径
    ├── settings.json              # CMake + Cortex-Debug 配置
    └── launch.json                # F5 一键烧录调试
```

---

## 四、整体工作流程

### 阶段一：信号采样与频谱分析

```
按键触发 key=2
    ↓
ADC1 DMA 采样 1024 点（TIM3 触发，采样率 = 信号频率 × 64）
    ↓
arm_cfft_f32() 1024 点复数 FFT
    ↓
arm_cmplx_mag_f32() 求幅值谱 → Amplitude_Data1[512]
    ↓
Demultiplex() 分离两路信号
    ├── 找幅值谱中最大的两个峰值（Max_SecondMax_Index）
    ├── 用 3 次/5 次谐波幅度比判断波形类型
    │     ├── 正弦波：基频 >> 3 次谐波（幅度比 > 30）
    │     └── 三角波：基频与 3 次谐波幅度比 < 17~20
    └── 输出 Wave_Type[0/1]（0=正弦 1=三角）和 Basic_Freq[0/1]
```

### 阶段二：DDS 波形重建

```
频率字 = 目标频率 × 2^28 / 10MHz

小数频率字分解：
  freq_word = 2684355.0 / 100000.0 × Basic_Freq    (浮点数)
  real_freq_word[0] = floor(freq_word)               (低频率字 N)
  real_freq_word[2] = real_freq_word[0] + 1           (高频率字 N+1)
  delay_flag = 4 - round(小数部分 / 0.25)             (0~16，控制切换节奏)

每 16 拍一轮：
  delay_flag 拍用低频率字 N → 平均频率偏低
  (16 - delay_flag) 拍用高频率字 N+1 → 平均频率偏高
  通过改变 delay_flag 模拟带小数的精确频率
```

### 阶段三：PID 锁相跟踪

```
每 200ms（TIM7 中断置 flag_200ms）：
    ↓
AD630_MeasureWindow()
    ├── 连续采样 8 次（间隔 10ms）
    ├── 计算 mean_mv、ac_rms_mv、pp_mv、slope_mv_s
    └── 返回 AD630LockMetric
    ↓
PLLPhase_UpdateWindow()
    ├── 未锁定阶段（SEARCH）：
    │     ├── 判断 ac_rms_mv < 10mV 且 slope < 100mV/s 连续 3 次
    │     ├── 满足 → 锁定，记录 target_mv
    │     └── 不满足 → 按固定方向逐步调 delay_flag 减小摆动
    └── 已锁定阶段（LOCKED）：
          ├── err_mv = mean_mv - target_mv
          ├── PI 控制（kp=-0.1, ki=0.05, kd=0.0）
          └── 每次最多调 1 格 delay_flag
```

---

## 五、核心代码详解

### 1. [main.c](Core/Src/main.c) — 主控制流程

**硬件**: STM32F407 整机、按键、LED、串口屏

**核心逻辑**:

```
main()
 ├── 初始化 ADC、DMA、TIM、USART、GPIO
 ├── ads8688_set()          配置 ADC 为 CH0+CH1 自动扫描，±10.24V 量程
 ├── AD9833_Init()          复位两路 DDS
 ├── HAL_TIM_Base_Start_IT(&htim7)  启动 200ms 反馈定时器
 └── while(1) 主循环
       ├── ADS8688_Service()       处理 ADC 数据就绪
       ├── 串口屏命令解析（key=2 启动分离、0x02 设置相位差）
       ├── [key=2] FFT采样+分离+重建 (一次)
       └── [flag3=1] 持续 PID 反馈调整 (每 200ms)
```

**关键全局变量**:

| 变量 | 含义 |
|------|------|
| `Wave_Type[2]` | 两个信号的波形类型: 0=正弦, 1=三角 |
| `Basic_Freq[2]` | 识别出的两路基波频率 (Hz) |
| `real_freq_word[4]` | 频率字: [0]=A低, [2]=A高, [1]=B低, [3]=B高 |
| `delay_flag[2]` | 频率字切换延时: 0~16 |
| `flag3` | 是否进入持续反馈模式 |
| `flag_200ms` | TIM7 每 200ms 置 1，触发一次 PID 调整 |

---

### 2. [ADS8688.c](User/Src/ADS8688.c) / [ADS8688.h](User/Inc/ADS8688.h) — ADC 驱动

**硬件**: ADS8688（16bit SAR ADC，SPI 接口）

**引脚连接**（GPIO 模拟 SPI）:

| STM32 引脚 | ADS8688 引脚 | 功能 |
|-----------|-------------|------|
| PD0 | RST | 硬件复位 |
| PD1 | CONVST/DAISY | 转换启动 |
| PD2 | CS | 片选 |
| PD3 | SCLK | 时钟 |
| PD4 | SDI | 数据输入（命令） |
| PD5 | SDO | 数据输出（采样值） |

**关键函数**:

| 函数 | 作用 |
|------|------|
| `ads8688_set()` | 上电初始化：自动扫描 CH0+CH1、±10.24V 量程 |
| `ADS8688_Service()` | 主循环中调用，处理采样请求并读取数据 |
| `Get_AUTO_RST_Mode_Data()` | 读取两通道 ADC 原始码 |
| `ADS8688_CodeToMilliVolt()` | 码值转 mV: `(code - 32768) / 32768 × 5120` |

---

### 3. [AD9833.c](User/Src/AD9833.c) / [AD9833.h](User/Inc/AD9833.h) — DDS 驱动

**硬件**: AD9833 ×2（可编程波形发生器，SPI 接口）

**两路 DDS 共用 SPI 时钟和数据线，通过独立 FSYNC 片选**:

| 通道 | FSYNC | SCLK | SDATA |
|------|-------|------|-------|
| A 路 (A') | PB12 | PB13 | PB15 |
| B 路 (B') | PD12 | PD13 | PD15 |

**关键常量和函数**:

```c
#define FCLK 10000000U    // DDS 主时钟 = 10MHz
#define RealFreDat (268435456.0 / FCLK)  // 频率转换系数

// 频率字 = 目标频率(Hz) × 2^28 / 10MHz
// 例如: 50kHz → 268435456 × 50000 / 10000000 = 1,342,177
```

| 函数 | 作用 |
|------|------|
| `AD9833_Init()` | 初始化两路 DDS，写入复位命令 |
| `AD9833_SetFrequency(reg, fout, type)` | 设置频率寄存器 |
| `AD9833_SetPhase(reg, val)` | 设置相位寄存器（0~4095 对应 0~360°） |
| `AD9833_SetWave(type)` | 选择波形: `AD9833_OUT_SINUS` 正弦 / `AD9833_OUT_TRIANGLE` 三角 |
| `adjust_channel_freq(ch, freq, type)` | 便捷函数：指定通道 (0=A,1=B) 设频率和波形 |
| `adjust_channel_phase(ch, phase, type)` | 便捷函数：指定通道设相位 |
| `together_freq(freq_A, freq_B)` | 两路**同步**写频率寄存器（减小时间差） |
| `together_phase(phase_A, phase_B)` | 两路**同步**写相位寄存器 |
| `set_clock()` | 配置 PC9(MCO2) 输出 10MHz HSE/2 给 AD9833 当主时钟 |

**注意**: `force` 全局变量控制模式——`force=0` 表示按频率值计算频率字，`force=1` 表示直接写入频率字。

---

### 4. [calculate.c](User/Src/CALCULATE/calculate.c) / [calculate.h](User/Inc/CALCULATE/calculate.h) — 频谱分析与信号分离

**硬件**: 无（纯算法，处理 ADC 采样后的数据）

**核心函数详解**:

#### `Demultiplex(Mag, Wave_Type, Basic_Freq, len, disting_freq)` — 信号分离

**输入**:
- `Mag[512]`: FFT 幅值谱
- `disting_freq = 640000`: 采样率

**算法**:
1. 找幅值谱中最大的两个峰值 `Index[0]` > `Index[1]`
2. 对最大值峰，计算 `Max_Amp / 3rd_Harmonic_Amp` 比值
   - 比值 > 30：该路信号是**正弦波**（基频远大于 3 次谐波）
   - 比值 < 30：该路信号是**三角波**（有明显的 3 次谐波）
3. 对次大值峰做同样判断
4. 特殊处理：如果次大值的 3 倍频恰好等于最大值的基频（谐波重合），改用 5 次谐波判断
5. 频率 = `disting_freq × Index / 1024`

**其他函数**:

| 函数 | 作用 |
|------|------|
| `Max_SecondMax_Index()` | 一次遍历找最大+次大值索引 |
| `Max_Float_WithinRange(left, right)` | 在指定范围找最大值（用于找谐波） |
| `adjust_adc_sample_freq(f)` | 调整 ADC 采样率 = `f × 64`（每周期 64 点），上限 640kHz |

---

### 5. [pid_phase.c](User/Src/CALCULATE/pid_phase.c) / [pid_phase.h](User/Inc/CALCULATE/pid_phase.h) — PID 锁相控制

**硬件**: AD630 锁相放大器 + ADS8688 采样

**AD630 原理**: AD630 是模拟乘法器。对同频信号，乘法输出包含直流分量（正比于相位差余弦）+ 二倍频分量。经过低通滤波后，直流分量反映相位关系。当 A' 与 A 完全锁定时，AD630 输出稳定直流；频率越接近，输出越接近直流（纹波越小）。

**核心数据结构**:

```c
typedef struct {
    float mean_mv;      // 窗口平均电压 (mV)
    float ac_rms_mv;    // 交流 RMS（越小越稳定）
    float min_mv;       // 最小值
    float max_mv;       // 最大值
    float pp_mv;        // 峰峰值
    float slope_mv_s;   // 斜率 (mV/s)（越小越稳定）
} AD630LockMetric;
```

**两阶段工作模式**:

| 阶段 | 状态名 | 条件 | 策略 |
|------|--------|------|------|
| 搜索 | SEARCH | `ac_rms_mv > 10mV` 或 `slope > 100mV/s` | 固定方向逐步调 delay_flag，减小摆动 |
| 锁定 | LOCKED | 连续 3 个窗口满足条件 | PI 控制，每次最多调 1 格 delay_flag |

**PID 参数**:

```c
pll_kp = -0.1f;          // P 项（负号表示方向）
pll_ki =  0.05f;         // I 项
pll_kd =  0.0f;          // D 项已关闭
pll_max_corr_delay = 16.0f;  // 积分限幅
freq_word_offset = ±5;   // 频率字偏移范围
```

**关键函数**:

| 函数 | 作用 |
|------|------|
| `AD630_MeasureWindow(metric, count, interval_ms)` | 采集 count 个点，计算统计量 |
| `PLLPhase_UpdateWindow(ch, metric, delay_flag, freq_word)` | 主 PID 逻辑（两阶段） |
| `PLLPhase_ResetRuntime(delay_flag, freq_word)` | 新分离完成时重置 PID 状态 |
| `PLLPhase_IsLocked(ch)` | 查询通道是否已锁定 |
| `PLLPhase_ApplyDelayStep(ch, step, ...)` | 安全调整 delay_flag（含越界处理） |

**debug 输出格式**:
```
AD630_PLL ch=0 state=LOCKED mean_mv=150.2 ac_rms_mv=3.1 pp_mv=8.5 slope_mv_s=12.3 target_mv=150.0 delay=8 offset=0 dir=0
```

---

### 6. [windowfunction.c](User/Src/CALCULATE/windowfunction.c) / [windowfunction.h](User/Inc/CALCULATE/windowfunction.h) — 窗函数库

**硬件**: 无（纯算法）

**支持的窗函数**:

| 窗函数 | 特点 | 适用场景 |
|--------|------|----------|
| Boxcar（矩形） | 频率分辨率最高，泄漏最大 | 测量精确频率 |
| Hanning | 主瓣宽，旁瓣低 | 通用 |
| Hamming | 旁瓣更低 | 分离邻近频率 |
| Blackman | 旁瓣极低 | 测微弱信号 |
| Flattop | 幅度最准，主瓣最宽 | 精确测幅值 |
| Triang（三角） | 介于矩形和 Hanning 之间 | — |

当前代码默认**不加窗**（`WithoutWinFun → Boxcar`），即矩形窗。

---

## 六、为什么信号会漂移

这是本项目的核心难点。系统存在**两个独立时钟域**的竞争：

```
外部信号源（晶振 X₁）→ A, B          STM32 系统（晶振 X₂）→ A', B'
         ↘                              ↗
               AD630 锁相检测 ← 两者相位差
```

两个晶振之间即便标称同频，实际也差 10~50ppm。50kHz 下这意味每秒漂 0.25~2.5Hz，几秒后波形就明显移位。

**PID 在做什么**：通过微调 `delay_flag`（小数频率字）来补偿这个频率差。但 PID 的补偿范围有限（±5 个频率字 ≈ ±0.2Hz），如果漂移超出了这个范围，PID 就无能为力了。

**AD630 锁定条件测试数据**（来自 `50.020：直流+990mV.md`）：

| A' 频率 | AD630 直流偏置 | 峰峰值 | 状态 |
|---------|---------------|--------|------|
| 50.000kHz | 1.080V | 5.960V | 最大摆动——**未锁定** |
| 50.020kHz | 990mV | 1.00V | 接近锁定 |
| 49.980kHz | 990mV | 0.960V | 接近锁定 |

**结论**：当 A' 频率偏离 A 超过约 0.02kHz 后，AD630 输出开始剧烈摆动。PID 必须在 ±0.02kHz 内锁定，这对晶振精度提出了很高要求。

**硬件改进建议**（不改代码的前提下）：
1. 用高精度有源温补晶振（TCXO，±0.5ppm）给 AD9833 提供 10MHz 时钟
2. 或让信号源和你的板子共用同一个时钟源（两者时钟同源，彻底消除频差）

---

## 七、构建与烧录

### 环境要求

- **编译器**: ARM GNU Toolchain (`arm-none-eabi-gcc` ≥ 14.2)
- **构建系统**: CMake ≥ 4.3 + Ninja ≥ 1.13
- **烧录工具**: OpenOCD ≥ 0.12 + ST-Link V2
- **IDE**: VSCode + CMake Tools + Cortex-Debug

### 编译

```bash
cmake --preset Debug
cmake --build build/Debug
```

### 烧录

```bash
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
  -c "program build/Debug/test0.elf verify reset exit"
```

或 VSCode 中按 F5（Cortex-Debug 自动编译+烧录+调试）。

---

## 八、串口屏通信协议

| 命令 | 含义 |
|------|------|
| `p2.pic=%d\xff\xff\xff` | 设置 A 路波形图标 (1=正弦, 2=三角) |
| `p3.pic=%d\xff\xff\xff` | 设置 B 路波形图标 |
| `t0.txt="%.2fkHz"\xff\xff\xff` | 显示 A 路频率 |
| `t1.txt="%.2fkHz"\xff\xff\xff` | 显示 B 路频率 |
| `message.txt="xxx"\xff\xff\xff` | 状态消息 |

串口屏向 STM32 发送：
- `0x01 0x00` → 触发波形分离（等价于按 KEY0）
- `0x02 xx` → 设置相位差（0~72，对应 0°~360°，每格 5°）

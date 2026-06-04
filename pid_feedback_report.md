# Codex Prompt

你现在要修改STM32工程中的AD630反馈控制逻辑。目标不是让AD630输出等于初始化时测得的某个target电压，而是先判断AD630输出是否已经成为稳定直流。当前代码的问题是：v_lock_mv[ch]来自初始化后get_phaseV(Vot_old,2,32)得到的瞬时平均值，这个值可能是在AD630输出仍然摆动时保存下来的错误target，导致系统围绕某个中心震荡但不能最终稳定。

请在现有代码基础上做最小改动，不要重构无关模块，不要改动波形识别、FFT、DDS基础输出逻辑。重点修改User/Src/CALCULATE/pid_phase.c、User/Inc/CALCULATE/pid_phase.h，以及Core/Src/main.c中调用PLLPhase_Reset/PLLPhase_Update的位置。

核心目标：
1.不要在初始化阶段立刻把Vot_old保存为最终target。
2.新增“窗口统计”方式判断AD630输出是否已经稳定直流。
3.系统未锁定前，使用窗口统计结果进行锁定判断和慢速频率调整。
4.系统确认锁定后，才把稳定窗口的mean_mv保存为v_target_mv[ch]。
5.锁定后再用慢速PI控制维持mean_mv接近v_target_mv[ch]。

请实现以下修改。

一、新增窗口统计结构体

在pid_phase.h中增加：

typedef struct {
    float mean_mv;
    float ac_rms_mv;
    float min_mv;
    float max_mv;
    float pp_mv;
    float slope_mv_s;
} AD630LockMetric;

并新增函数声明：

void PLLPhase_ResetRuntime(uint16_t delay_flag[2], uint32_t real_freq_word[4]);
uint8_t PLLPhase_UpdateWindow(uint8_t ch,
                              const AD630LockMetric *metric,
                              uint16_t delay_flag[2],
                              uint32_t real_freq_word[4]);
uint8_t PLLPhase_IsLocked(uint8_t ch);

注意：
\- 保留原有PLLPhase_Reset和PLLPhase_Update接口，避免其他地方编译失败。
\- 但主流程应逐步改用PLLPhase_ResetRuntime和PLLPhase_UpdateWindow。

二、新增窗口采样函数

在pid_phase.c中新增一个函数，用ADS8688连续采集一段窗口并计算AD630LockMetric。

功能：
1.每隔interval_ms读取一次ADS8688当前通道电压，累计sample_count次。
2.计算mean_mv、min_mv、max_mv、pp_mv。
3.计算ac_rms_mv，即sqrt(Σ(v[i]-mean)^2/N)。
4.计算slope_mv_s，允许先用简单算法：(last_mv-first_mv)/total_time_s。
5.返回1表示成功，0表示失败。

当前工程中ADS8688访问方式已经由主循环通过ADS8688—Service提供数据，不要在窗口函数里和TIM7中断并发访问ADS8688。优先采用已有全局最新采样值缓存,,不能引入新的SPI并发风险。但是可以修改ADS采样的频率（定时器频率），因为目前的ADS采样完全供反馈使用。

三、修改反馈状态逻辑

在pid_phase.c中增加每个通道的状态变量：

static uint8_t lock_confirmed[2];
static uint8_t stable_count[2];
static float v_target_mv[2];

PLLPhase_ResetRuntime中：
1.不要保存Vot_old为最终target。
2.清零lock_confirmed、stable_count、积分项、上一误差。
3.保存base_delay_flag和base_freq_word。
4.初始化v_target_mv为0，但不能作为有效target使用。

四、锁定判断

在PLLPhase_UpdateWindow中，分两个阶段。

阶段1：未锁定阶段

if(lock_confirmed[ch]==0)：

使用metric判断AD630是否稳定：

建议阈值先定义为宏或static变量：
\#define AD630_LOCK_RMS_TH_MV      10.0f
\#define AD630_LOCK_SLOPE_TH_MV_S  100.0f
\#define AD630_LOCK_STABLE_NEED    3

判断条件：
metric->ac_rms_mv < AD630_LOCK_RMS_TH_MV
fabsf(metric->slope_mv_s) < AD630_LOCK_SLOPE_TH_MV_S

如果连续AD630_LOCK_STABLE_NEED个窗口满足：
\- lock_confirmed[ch]=1
\- v_target_mv[ch]=metric->mean_mv
\- 清零积分项i_term_delay[ch]
\- prev_err_mv[ch]=0
\- 返回1

如果不满足：
\- stable_count[ch]=0
\- 不要使用metric->mean_mv-v_target_mv做PID
\- 使用“降低摆动”的策略做频率微调

最小实现策略：
沿用现有delay_flag和freq_word_offset调整框架，先不要采用扰动寻优，而是由代码写定极性。

if(lock_confirmed[ch]==1)：

用误差：
err_mv=(metric->mean_mv-v_target_mv[ch])*pll_sign[ch];

使用慢速PI：
\- pll_kd改为0.0f，不使用D项。
\- pll_ki给一个很小正数，例如0.002f，可放成static float方便调参。
\- pll_kp建议比原来小，例如0.02f~0.05f，不要继续用0.2f直接round成大步。
\- 积分限幅保留，防止积分过大。
\- 输出仍然作用到delay_flag，但每次更新最大只允许变化1格，避免抖动。

注意：
不要每次都用base_delay_flag[ch]-delay_corr直接跳变很多格。应改为：
if(delay_corr>0) next_delay_flag=delay_flag[ch]-1;
else if(delay_corr<0) next_delay_flag=delay_flag[ch]+1;
else next_delay_flag=delay_flag[ch];

然后复用现有0~16边界和freq_word_offset逻辑。

五、修改main.c调用逻辑

原来主循环每200ms拿ads_sample调用PLLPhase_Update(ch,ads_sample[ch],delay_flag,real_freq_word)。

改成：
1.每个反馈周期不要只用单点ads_sample。
2.调用窗口统计函数得到AD630LockMetric metric[2]。
3.A通道调用PLLPhase_UpdateWindow(0,&metric[0],delay_flag,real_freq_word)。
4.B通道调用PLLPhase_UpdateWindow(1,&metric[1],delay_flag,real_freq_word)。
5.初始化时原来PLLPhase_Reset(Vot_old,delay_flag,real_freq_word)改为PLLPhase_ResetRuntime(delay_flag,real_freq_word)。不要再把Vot_old作为最终锁定target。

如果AD630_MeasureWindow不适合放在pid_phase.c，也可以放在main.c附近，但必须保持接口清晰，不要产生ADS8688并发访问。

六、调试输出

增加必要printf调试信息，便于观察锁定过程。每个通道每次窗口更新打印：

AD630_PLL ch=%d state=%s mean_mv=%.3f ac_rms_mv=%.3f pp_mv=%.3f slope_mv_s=%.3f target_mv=%.3f delay=%u offset=%d dir=%d

state为SEARCH或LOCKED。

注意：
\- 不要在高频中断中printf。
\- printf只放在主循环反馈更新处。
\- 不要影响TIM中断实时性。

七、保留兼容性

1.不再保留之前的反馈算法和变量，采用新的实现
3.不要改DDS频率字轮换主逻辑，只调整delay_flag和real_freq_word的更新策略。
4.所有新增函数必须在头文件中声明，避免隐式声明。
5.确保工程能通过编译。

八、验收标准

修改完成后，代码应满足：
1.初始化后不会立即把Vot_old作为最终target。
2.只有当AD630输出窗口满足ac_rms小、slope小，并且连续多个窗口稳定时，才确认锁定。
3.锁定后target来自稳定窗口mean_mv。
4.未锁定阶段主要目标是让AD630输出摆动减小，而不是追某个固定电压。
5.锁定阶段用慢速PI微调，D项关闭。
6.delay_flag每次最多变化1格，避免来回大幅跳变。
7.打印信息能看出SEARCH到LOCKED的状态变化。
8.不引入ADS8688软件SPI并发访问风险。

请先给出修改计划，然后直接修改代码。修改后列出变更文件、关键函数、以及为什么这样改可以避免“围绕中心震荡但不能最终稳定”的问题。

# PID 反馈方法说明报告

## 1. 反馈链总览

当前反馈目标是让两路 DDS 输出在锁相检测点维持初始锁定状态。代码没有直接把 PID 输出写成 DDS 频率字，而是先调 `delay_flag`；当 `delay_flag` 越界时，再有限度地微调 DDS 频率字。

主要代码位置：

- 全局控制量：`Core/Src/main.c:87-88`
  - `real_freq_word[4]`：DDS 频率字，`0/2` 为 A 通道低/高频率字，`1/3` 为 B 通道低/高频率字。
  - `delay_flag[2]`：频率字切换延时，范围 `0~16`。当前注释含义是 `0` 为立即切高频率字，`16` 为整轮保持低频率字。
- PID 接口声明：`User/Inc/CALCULATE/pid_phase.h:8-9`
  - `PLLPhase_Reset(lock_mv, delay_flag, real_freq_word)`
  - `PLLPhase_Update(ch, ads_code, delay_flag, real_freq_word)`
- PID 实现：`User/Src/CALCULATE/pid_phase.c:20-168`

## 2. 反馈量来源

反馈量来自 ADS8688 采到的锁相输出电压。

### 2.1 运行时反馈采样

ADS8688 服务函数读取两路锁相输出 ADC 原始码，并写入全局缓冲：

- `User/Src/ads8688.c:149-154`
  - `Get_AUTO_RST_Mode_Data(sample, 2U)` 读取两路 ADC。
  - `v_suoxiang[0] = sample[0]`
  - `v_suoxiang[1] = sample[1]`
  - `ads8688_data_ready = 1U`

主循环每 200 ms 检查一次反馈条件：

- `Core/Src/main.c:311-329`
  - 条件：`flag_200ms == 1`、`ads8688_data_ready == 1U`、`ads8688_fault == ADS8688_OK`
  - 复制 `v_suoxiang[0/1]` 到 `ads_sample[0/1]`
  - A 通道调用 `PLLPhase_Update(0U, ads_sample[0], delay_flag, real_freq_word)`
  - B 通道调用 `PLLPhase_Update(1U, ads_sample[1], delay_flag, real_freq_word)`

`flag_200ms` 由 TIM7 中断置位：

- `Core/Src/tim.c:169-173`

### 2.2 ADC 码到电压

PID 内部把 ADS8688 原始码转换为毫伏：

- `User/Src/CALCULATE/pid_phase.c:120`
  - `v_now_mv = ADS8688_CodeToMilliVolt(ads_code)`
- `User/Src/ads8688.c:124-126`
  - `((code - 32768) / 32768) * 5120`

因此 PID 实际使用的反馈量单位是 mV。

## 3. target 值与 target 量含义

target 值保存在 `v_lock_mv[ch]`，来源是初始化锁定时测得的锁相输出电压。

### 3.1 target 如何获得

在识别出基础频率并生成初始 DDS 输出后，主循环等待 100 ms，然后调用：

- `Core/Src/main.c:431-439`
  - `get_phaseV(Vot_old, 2, 32)`
  - 成功后 `PLLPhase_Reset(Vot_old, delay_flag, real_freq_word)`

`get_phaseV()` 的具体含义：

- `User/Src/CALCULATE/pid_phase.c:175-203`
  - 连续读取 ADS8688 `times` 次。
  - 当前调用是 `times = 32`，即平均 32 次采样。
  - 平均后的 ADC 码转换为 mV，写入 `Vot_old[0/1]`。

`PLLPhase_Reset()` 保存 target：

- `User/Src/CALCULATE/pid_phase.c:92-104`
  - `v_lock_mv[ch] = lock_mv[ch]`
  - `v_filt_mv[ch] = lock_mv[ch]`
  - `base_delay_flag[ch] = PLLPhase_ClampDelay(initial_delay_flag[ch])`
  - `base_freq_word[0..3] = initial_freq_word[0..3]`

### 3.2 target 的物理含义

`v_lock_mv[ch]` 不是目标频率，也不是目标频率字。它是“刚完成初始生成/锁相时，锁相检测输出的电压基准”。

后续反馈的目标是让实时锁相输出电压 `v_now_mv` 回到这个基准附近：

- 当前值：`v_now_mv`
- target：`v_lock_mv[ch]`
- 误差：`v_filt_mv[ch] - v_lock_mv[ch]`

如果外部相位关系或频率细微偏差导致锁相输出电压偏离初始值，PID 就通过调节 DDS 平均频率，让电压回到 target。

## 4. PID 误差与 P/I/D 计算

PID 参数位置：

- `User/Src/CALCULATE/pid_phase.c:20-26`
  - `pll_kp = 0.2f`
  - `pll_ki = 0.0f`
  - `pll_kd = -0.03f`
  - `pll_alpha = 0.5f`
  - `pll_err_dead_mv = {5.0f, 5.0f}`
  - `pll_sign = {1.0f, 1.0f}`

误差计算流程：

- `User/Src/CALCULATE/pid_phase.c:124`
  - 一阶滤波：`v_filt_mv[ch] += pll_alpha * (v_now_mv - v_filt_mv[ch])`
- `User/Src/CALCULATE/pid_phase.c:126`
  - 误差：`err_mv = (v_filt_mv[ch] - v_lock_mv[ch]) * pll_sign[ch]`
- `User/Src/CALCULATE/pid_phase.c:127-129`
  - 死区：误差小于 `5 mV` 时置 0。

PID 输出：

- `User/Src/CALCULATE/pid_phase.c:131-143`
  - D 项：`d_term_delay = pll_kd * (err_mv - prev_err_mv[ch])`
  - I 项：`i_term_delay[ch] += pll_ki * err_mv`
  - I 项限幅：`[-16, +16]`
  - 总输出：`delay_corr = round(I + P + D)`

这里的 PID 输出量 `delay_corr` 不是频率字，而是 `delay_flag` 的修正量。

## 5. PID 输出如何作用到 delay_flag

PID 先计算目标 delay：

- `User/Src/CALCULATE/pid_phase.c:143-144`
  - `delay_corr = PLLPhase_RoundToInt(...)`
  - `next_delay_flag = base_delay_flag[ch] - delay_corr`

如果 `next_delay_flag` 在 `0~16` 内：

- `User/Src/CALCULATE/pid_phase.c:164-165`
  - 直接写入 `delay_flag[ch]`

主循环随后使用 `delay_flag` 控制低/高频率字切换：

- `Core/Src/main.c:273-288`
  - 每轮开始写低频率字 `real_freq_word[0/1]`
  - 到切换时刻后写高频率字 `real_freq_word[2/3]`
- `Core/Src/main.c:335-338`
  - `flag_A_now_times = delay_flag[0]`
  - `flag_B_now_times = delay_flag[1]`
  - `delay_flag <= 0` 时立即切到高频率字

因此：

- `delay_flag` 越小，高频率字占比越高，平均频率越高。
- `delay_flag` 越大，低频率字占比越高，平均频率越低。

## 6. delay_flag 越界后的频率字微调

当 `next_delay_flag < 0`，说明仅靠整轮高频率字还不够，需要进一步提高 DDS 平均频率：

- `User/Src/CALCULATE/pid_phase.c:146-153`
  - 若 `freq_word_offset[ch] < 5`，则 `freq_word_offset[ch]++`，并把 `delay_flag[ch] = 16`
  - 若已经到 `+5`，则保持 `+5`，`delay_flag[ch] = 0`，并恢复积分项

当 `next_delay_flag > 16`，说明仅靠整轮低频率字还偏高，需要降低 DDS 平均频率：

- `User/Src/CALCULATE/pid_phase.c:155-162`
  - 若 `freq_word_offset[ch] > -5`，则 `freq_word_offset[ch]--`，并把 `delay_flag[ch] = 0`
  - 若已经到 `-5`，则保持 `-5`，`delay_flag[ch] = 16`，并恢复积分项

频率字更新由以下函数完成：

- `User/Src/CALCULATE/pid_phase.c:71-81`
  - A 通道：更新 `real_freq_word[0]` 和 `real_freq_word[2]`
  - B 通道：更新 `real_freq_word[1]` 和 `real_freq_word[3]`
  - 更新值基于 `base_freq_word[] + freq_word_offset[ch]`

注意：每次 `PLLPhase_Update()` 最多只把 `freq_word_offset[ch]` 改 1，不支持一次越界多格。

## 7. 误差反向开关

误差方向由 `pll_sign[ch]` 控制：

- `User/Src/CALCULATE/pid_phase.c:26`
  - 当前：`{1.0f, 1.0f}`

如果某一路反馈方向反了，可以把对应通道改为 `-1.0f`：

- A 通道反向：`{-1.0f, 1.0f}`
- B 通道反向：`{1.0f, -1.0f}`
- 两路都反向：`{-1.0f, -1.0f}`

因为 `pll_sign` 作用在统一误差 `err_mv` 上，所以会同时反向 P、I、D 三项。

## 8. 当前反馈方法一句话总结

系统把初始锁定时的锁相输出电压保存为 target，之后每 200 ms 读取实时锁相输出电压，与 target 做差得到误差。PID 输出先调 `delay_flag`，改变低/高相邻 DDS 频率字的时间占比；当 `delay_flag` 走到边界仍不够时，再在 `±5` 个频率字范围内微调 `real_freq_word`，以防止长期误差把频率调得过远。

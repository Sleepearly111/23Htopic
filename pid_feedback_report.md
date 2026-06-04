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

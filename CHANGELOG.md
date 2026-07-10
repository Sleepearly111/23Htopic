# PID 参数修改记录

## 修改 1 — 2026-07-09

**问题**：锁住一小段时间后慢慢漂走，锁不住

**根因分析**：
- `pll_ki = 0.05`，积分项累积速度太慢，追不上漂移速度
- `PLL_PHASE_FREQ_WORD_LIMIT = 5`，频率字修正范围只有 ±5（≈ ±0.19Hz），PID 很容易触底
- `pll_err_dead_mv = 5.0mV`，5mV 以内的小偏差不修正，小漂移被忽视，积累成大漂移

**修改**：

| 参数 | 旧值 | 新值 | 效果 |
|------|------|------|------|
| `pll_ki` | 0.05 | 0.12 | 积分速度 ×2.4，每 200ms 误差 10mV 时 I 项积累 +1.2 |
| `PLL_PHASE_FREQ_WORD_LIMIT` | 5 | 20 | 频率字修正范围扩大到 ±20（≈ ±0.75Hz） |
| `pll_err_dead_mv` | 5.0 | 2.0 | 死区从 ±5mV 缩小到 ±2mV，小偏差也能触发修正 |

**验证方法**：烧录后串口观察 AD630_PLL 日志，看 state=LOCKED 能否持续保持

**文件**：`User/Src/CALCULATE/pid_phase.c`

---

## 修改 2 — 2026-07-10

**问题**：30kHz 能锁住，50kHz 锁不住，慢慢漂走

**根因分析**：

1. **`disting_freq` 写死 640000，但实际采样率不对**：
   - TIM3_Freq_Set(640000) 计算 `arr = 84M / 640k - 1 = 130`
   - 实际采样率 = 84,000,000 / 131 = **641,221 Hz**，不是 640,000
   - FFT 频率估计用了错的采样率值，导致 DDS 输出频率与输入信号有固定偏差

2. **信号源晶振误差随频率等比放大**：
   - 信号源若用普通晶振（±20ppm），50kHz 时误差 ±1Hz，30kHz 时 ±0.6Hz
   - 30kHz 时 PID 能覆盖，50kHz 时超出修正上限

**修改**：

| 文件 | 改动 | 效果 |
|------|------|------|
| `calculate.h` | `void adjust_adc_sample_freq()` → `uint32_t adjust_adc_sample_freq()` | 返回实际采样率 |
| `calculate.c` | 函数末尾计算 `arr` 和 `actual_f` 并返回 | 84M/131=641221 返回给调用方 |
| `main.c` | `disting_freq` 改用 `actual_sample_freq` 而非写死 640000 | Demultiplex 频率估计准确 |
| `pid_phase.c` | `PLL_PHASE_FREQ_WORD_LIMIT` 20 → **60** | 修正范围扩大到 ±2.24Hz，覆盖 ±20ppm @ 100kHz |

**文件**：`calculate.h`、`calculate.c`、`main.c`、`pid_phase.c`

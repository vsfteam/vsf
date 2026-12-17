# VSF Arch Systimer (`NORMAL_TIMER`) 跨架构契约与 Cortex-M 校准指南

本文说明 `VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER` 下通用抽象层（`source/hal/arch/vsf_arch_abstraction.c`）提供的 3 个低层弱钩子、对其他架构的兼容性边界、Cortex-M 24-bit SysTick 实现契约，以及停表偏移补偿宏 `VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION` 的校准方法。

---

## 一、跨架构弱钩子与兼容性边界

### 1. 新增的 3 个 `VSF_CAL_WEAK` 弱钩子
定义在 `source/hal/arch/__vsf_arch_interface.h` 与 `source/hal/arch/vsf_arch_abstraction.c`（严格位于 `#if VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER` 区间内）：

| 弱钩子 | 调用前提 | 弱默认实现（供其他 `NORMAL_TIMER` 架构直接复用） | 架构覆写收益 |
|---|---|---|---|
| `vsf_systimer_low_level_rearm(cur_reload, *new_reload)` | 调用者已关中断 | 停表 $\rightarrow$ 读 `elapsed` + pending 补偿 $\rightarrow$ 写 reload/reset/clear/int_enable/enable | Cortex-M 单次内联 PPB 操作，消除 7 次跨 TU 调用与 3 对嵌套关中断 |
| `vsf_systimer_low_level_ovf_ack(void)` | 调用者已关中断 | `vsf_systimer_clear_int_pending_bit(); return 1u;` | Cortex-M 无状态消费 `systick_wrap_cnt + COUNTFLAG`，仅在 `wraps > 0` 时清 `PENDSTCLR`（`wraps == 0` 时保留 pending 避免吞掉新周期中断），返回精确回绕数（`0` 或 `>= 1`） |
| `vsf_systimer_low_level_get_elapsed(cur_reload)` | 调用者已关中断 | `get_tick_elapsed()` + `if (check_pending())` 补 `cur_reload` 并重读 | Cortex-M O(1) 无循环单次夹读；**64-bit 硬件定时器**覆写后可单次直读计数器，零双读代价 |

### 2. 对仓库内其他架构的实际影响

| 架构 | `VSF_SYSTIMER_CFG_IMPL_MODE` | 影响说明 |
|---|---|---|
| **RISC-V (`rv`)** | `VSF_SYSTIMER_IMPL_WITH_COMP_TIMER` | 完全未改动，编译与行为零影响 |
| **Linux / macOS / Windows / FreeRTOS** | `VSF_SYSTIMER_IMPL_REQUEST_RESPONSE` | 完全未改动，编译与行为零影响 |
| **任意架构 `TICK_MODE`** | `VSF_SYSTIMER_IMPL_TICK_MODE` | 完全未改动，编译与行为零影响 |
| **`cortex-a` / `mcs51` / `template`** | `VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER` | 均未修改架构源码，条件编译下直接复用 3 个弱默认实现（`cortex-a` 与 `template` 当前为占位实现，`low_level_init` 返回 `VSF_ERR_NOT_SUPPORT`） |
| **Cortex-M (`cortex-m`)** | `VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER` | 覆写全部 3 个弱钩子，解决高频重装漂移、多优先级抢占丢/重复回绕及 `CVR`/`COUNTFLAG` 撕裂读问题 |

---

## 二、Cortex-M 24-bit SysTick 设计与前置契约

1. **无状态 `ovf_ack()` + 回绕计数器 `systick_wrap_cnt`**：
   - 每次读取 `SYST_CSR` 观察到 `COUNTFLAG` 即累加进 `__vsf_cm.systick_wrap_cnt`，避免 `TICKINT=0` 窗口内多次回绕折叠，也避免 `SCB->ICSR.PENDSTSET` 作为计账回退引发的双倍计账。
   - `ovf_ack()` 先消费 `systick_wrap_cnt + COUNTFLAG`，**仅在 `wraps > 0` 时**写 `SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk`；当高优先级抢占 `rearm()` 吸收旧周期后旧 ISR 恢复并观察到 `wraps == 0` 时，必须保留 `PENDSTSET`（不写 `PENDSTCLR`）以免吞掉新周期的中断。此时 `vsf_systimer_ovf_evt_handler()` 跳过重复计账与关 `TICKINT`，随后由 `on_arch_systimer_tick_evt()` 返回值决定是否分发幂等 `vsf_systimer_evthandler()`。
2. **O(1) 无循环单次夹读 `vsf_systimer_low_level_get_elapsed()`**：
   - 在单函数内执行 `w1 -> RVR/CVR -> w2`（Seqlock / Double-Read）：返回 `elapsed = w2 * wrap_period + ((w2 != w1) ? 0 : elapsed_in_period) + systick_cleared_ticks`，其中 `wrap_period = (cur_reload != 0) ? cur_reload : (RVR + 1)`。若 `w2 == w1`，`CVR` 与 `w1` 同属一个周期，结果精确；若 `w2 != w1`，说明调用区间内发生了回绕，直接线性化到精确回绕边界（当前周期内取 `0`）；`systick_cleared_ticks` 保存 `vsf_systimer_reset_counter_value()` 清零硬件计数器前已计入的周期内时间，并在下次 `rearm()` 时并入 `base`。零循环、零魔数、O(1) 确定最坏执行时间。
3. **ARM AN321 内存屏障**：
   - `vsf_systimer_low_level_rearm()` 在停表前插入 `__COMPILER_BARRIER()` 防止 `-O2` 将 SRAM 状态读写重排进停表窗口，并在停表后采样 `CSR/CVR` 前、以及写 `SCB->ICSR.PENDSTCLR` 后重启 SysTick 前各插入一条 `__DSB()`（参考 ARM AN321 §4.5），确保 PPB 写副作用在带写缓冲/超标量流水线核心（M7/M33/M55/M85）上生效。
4. **必须遵守的平台前置契约**：
   - **SysTick 外设独占**：`NORMAL_TIMER` 模式下，`SYST_CSR` / `SYST_RVR` / `SYST_CVR` 由 `vsf_systimer` 独占管理。因 `COUNTFLAG` 为读清位，除 VSF SysTick 驱动外，芯片/板级代码不得直接读取 `SysTick->CTRL` 或混用旧版 `SYSTICK.*` / `vsf_systick_*()` 寄存器封装（否则会偷清未锁存的回绕标志或破坏已排程的截止时间），也不得绕过抽象层单独调用底层 `vsf_systimer_set_reload_value()`。
   - **24-bit 饱和编码**：底层 `rearm()` 对 `< 2` 钳位至 `load = 1`（周期 `2`）；`>= 0xFFFFFF`（含 `set_idle()`）饱和至 `load = 0xFFFFFF`（实际周期 `0x1000000` 并回写 `*new_reload`）。
   - **1-bit `COUNTFLAG` 与 32-bit 累计回绕计数器物理边界**：Cortex-M SysTick 仅提供 1-bit `COUNTFLAG`，要保证严格零丢失，须同时满足：① 单次重装周期大于系统最大 `SYST_CSR` 观察间隔（包含连续关中断、高优先级 ISR 占用与 `TICKINT=0` 期间的调度延迟；Quint `vsf_stateless_mmio_bounded_latency` 在此前提下验证 `inv_zero_loss`）；② 两次消费点（`ovf_ack()` / `rearm()`）之间累计观测到的回绕数须小于 $2^{32}$（`uint32_t systick_wrap_cnt` 不溢出；`reset_counter_value()` 仅无损归零当前硬件计数值并保留 `systick_wrap_cnt`）。若偶发极短重装周期短于观察延迟，会产生一次慢偏（不会死锁、不会倒退、不会提前唤醒）；若连续多次触发 `COUNTFLAG` 饱和，慢偏会随之累计。如需亚微秒级自由定时且规避 1-bit 标志饱和，硬件上应选用 32/64-bit 比较匹配定时器（`COMP_TIMER`）。此外，`vsf_systimer_low_level_disable()` 仅停表并返回是否存在未消费回绕，不阻止已挂起 SysTick 异常在开中断后由内核重新调度重启。

---

## 三、`VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION` 偏移校准指南

### 1. 为什么默认值为 `0u`
`vsf_systimer_low_level_rearm()` 在重装期间短暂清除 `SYST_CSR.ENABLE`（停表窗口），因此默认 `VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION = 0u` 时，`vsf_systimer_get()` 会相对持续运行的 `DWT->CYCCNT` 呈现轻微负偏置（每次重装少计 $T_{\text{stop}}$ 个 CPU 周期）。

- **默认 `0u` 的必要性**：停表周期 $T_{\text{stop}}$ 随芯片 Flash 等待周期、I-Cache/预取、总线分频与编译器优化等级（`-O0`/`-Os`/`-O2`）变化。默认 `0u` 不引入任何额外正向补偿，在同源时钟、相同观察区间且满足计数器契约的理论计账模型下保证 `d_sys <= d_dwt`（实际双时钟采样仍受两端读取时间偏移影响）。
- **过补偿风险**：若配置的补偿值大于实际 $T_{\text{stop}}$，软件时钟会快于真实物理时间（正漂移），可能破坏驱动/协议中“至少等待 $T$”的硬件时序下界、在高频重装下引发提前唤醒，并破坏 `d_sys <= d_dwt` 的因果对齐。

### 2. 板级 4 步校准方法（基于 `DWT->CYCCNT`）
当固定芯片 + 固定主频 + 固定编译选项的产品需要近零漂移时，可在板级 `vsf_usr_cfg.h` 中校准并覆写 `VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION`：

1. **保持 `VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION = 0u`**，使能 `DWT->CYCCNT`（置位 `CoreDebug->DEMCR.TRCENA` 与 `DWT->CTRL.CYCCNTENA`）。
2. **批量均值估算**：记录 `(sys0, dwt0)`，循环执行 $N$ 次间隔约 $100\text{ }\mu\text{s}$ 的 `vsf_systimer_set()`（建议 $N = 2000$，重装目标周期大于间隔以隔离回绕干扰），末尾调用 1 次 `vsf_systimer_set_idle()`（总重装次数 $N_{\text{total}} = N + 1$），记录 `(sys1, dwt1)`。
3. **计算平均停表周期**：
   $$\overline{T}_{\text{stop}} = \frac{(dwt_1 - dwt_0) - (sys_1 - sys_0)}{N_{\text{total}}}$$
   注意：批量测量（包括 `hal.integ.systimer_drift` Case 5 的 512 次批量采样与批量 `overshoot`）只能估算**平均**停表开销，无法直接给出单次停表的严格下界。若直接运行板级 `hal.integ.systimer_drift` Case 5 进行校准（需 `NORMAL_TIMER + TICKLESS` 配置），必须显式传入目标主频与直接重装开关，例如 `cpu_mhz=288 direct_rearm=1`（默认 `cpu_mhz=0` / `direct_rearm=0` 不会执行批量重装校准），并重点检查 `cal_set_failures`（须为 `0`）、`rearm_dead_ticks_residual`、`rearm_comp_mean_estimate` 与 `overshoot`。
4. **测定最短停表周期估计值并保守取值**：若业务需要降低正漂移风险，可在关中断下对单次 `vsf_systimer_set()` 前后分别采集 `(sys_a, dwt_a)` 与 `(sys_b, dwt_b)`，跨多组代码/缓存热身状态统计 $\min\big((dwt_b - dwt_a) - (sys_b - sys_a)\big)$ 作为**实测估计值**并留出安全余量。需注意：有限采样最小值仍受采样偏移（DWT 与 systimer 读取非同时发生）与未覆盖执行路径限制，不构成形式化的严格下界；Case 5 的批量 `overshoot == 0` 也不能排除个别重装出现瞬时超前。对严格禁止提前唤醒的平台，必须具备可论证的停表下界，否则应保持默认 `0u`。配置后重跑压测确认无倒退（`backward_steps == 0`）、无批量超前（`overshoot == 0`）。

### 3. 实板校准参考数据（`hal.integ.systimer_drift` Case 1/2 3000 次定时器添加）
| 目标平台与编译配置 | `COMP = 0u` 实测残差 | 推荐保守补偿 / 精确均值补偿 | 精确均值补偿后实测漂移（Case 1 / Case 2） |
|---|---:|---:|---|
| AT32F435（Cortex-M4F @ 288 MHz, GCC 15.2 `-Os`, SRAM） | `29` cycles（`-370 ~ -371 / -348 ppm`） | `24u` / `29u` | `29u` 下 **`0 ppm` / `0 ppm`**（残差 `0 cyc`） |
| Cortex-M33 @ 144 MHz（IAR ARM 10.10.2 `-Ohs`, XIP Flash） | `23` cycles（`-596 / -562 ~ -564 ppm`） | `20u` / `23u` | `23u` 下 **`-2 ~ -3 ppm` / `-2 ppm`**（残差 `0 cyc`） |

> 注：不同编译选项、执行位置（SRAM/Flash/Cache）与压测负载下停表窗口会变化，生产环境如需严格避免过补偿，应以实测最短停表周期为上界取保守值。

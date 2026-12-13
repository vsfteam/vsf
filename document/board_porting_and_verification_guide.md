# VSF 新板/新芯片移植与分级验收指南

本文档面向为新开发板或新 MCU 移植 VSF HAL 与 `vsf-test` 的开发者，说明**最小接入步骤**、**芯片物理约束对齐**、**L0–L4 五级递进验收矩阵**与**真机常见踩坑排查**。

> 相关底层参考：
> - Quint 形式化规约与回归清单：`test/spec/README.md`、`test/spec/manifests/hal.yml`
> - HAL LV0 驱动开发与硅片陷阱：`document/agent/skills/vsf-hal-driver/modules/porting.md`

---

## 1. 新板接入最小 4 件套

把一块新板接入 VSF 规约测试框架，只需要完成以下 4 项最小改动：

### 1.1 配置宏（`vsf_usr_cfg.h`）

```c
#define VSF_USE_TEST                     ENABLED
#define VSF_TEST_CFG_SPEC_RUNNER         ENABLED
#define VSF_TEST_CFG_SPEC_SEQ            ENABLED   /* 支持主机下发 vt seq 动态序列 */
#define VSF_TEST_CFG_ASSERT_TRAP         ENABLED   /* 允许负向用例通过 longjmp 捕获预期 VSF_ASSERT */

/* 传输与 Guard Canary 缓冲区大小（须 >= 256 且 16B 对齐）：
 * 小 RAM MCU 用默认 256u；大 RAM 平台或 Host 可设为 4096u。 */
#define VSF_SPEC_BUF_SIZE                256u
```

**断言捕获钩子**：
- 若板子走标准 `vsf_trace_assert()`，`source/service/trace/vsf_trace.c` 已在 `VSF_TEST_CFG_ASSERT_TRAP == ENABLED` 时自动调用 `vsf_test_on_assert_fail()`。
- 若板子在 `vsf_usr_cfg.h` 中自定义了 `VSF_ASSERT(...)` 直接 `abort()` / 死循环，必须在中止前插入钩子：

```c
#define VSF_ASSERT(...)                                                                             \
    do {                                                                                            \
        if (!(__VA_ARGS__)) {                                                                       \
            extern bool vsf_test_on_assert_fail(const char *file, uint32_t line, const char *expr); \
            (void)vsf_test_on_assert_fail(__FILE__, (uint32_t)__LINE__, #__VA_ARGS__);              \
            abort();                                                                                \
        }                                                                                           \
    } while (0)
```

### 1.2 平台端口适配（`vsf_test_port_t`）

实现并注册 `vsf_test_port_t` 的 4 项基础能力：
1. **串口 I/O**：`write` / `read_char`（调试控制台承载 `@VT` 协议与 `vt` 命令行，推荐 115200 8N1）。
2. **微秒时钟**：`uptime_us` / `delay_ms`（供 `WAIT_CB`、`xfer_us` 与 `systimer` 漂移度量使用）。
3. **看门狗喂狗**：`wdt_feed`（供长耗时擦写/压测与 `wdt_probe` 复位验证使用）。
4. **跨复位持久化槽**：对接 `vsf_test_persist`（NoInit SRAM / RTC retention RAM + Magic + CRC32），用于 WDT/HardFault 跨重启自动上报并单次消费防死循环。

### 1.3 板级外设实例表（`vsf_board_test.c`）

为每个待测外设登记 `cap_tag`、`name` 与句柄，并在启动时把对应 `vsf_spec_ops_t` 注册到 `vsf_spec_runner_t`：

| `cap_tag` | 说明 | 示例实例名 |
|---|---|---|
| `hal.spi` / `hal.spi.link` | 单板自测 SPI / 双板对联 SPI | `spi2` / `spi1` |
| `hal.usart` / `hal.usart.link` | 单板自测 USART / 双板对联 USART | `usart3` / `usart2` |
| `hal.i2c` / `hal.i2c.link` | 单板自测 I2C / 双板对联 I2C | `i2c2` / `i2c1` |
| `hal.dma` | 内存到内存 DMA | `dma1` |
| `hal.gpio` / `hal.gpio.sync` | 通用 GPIO / 双板硬件微秒同步线 | `gpiod` / `pa1` |
| `hal.timer` / `hal.pwm` / `hal.exti` / `hal.flash` / `hal.wdt` / `hal.rtc` / `hal.adc` / `hal.dac` / `hal.rng` | 其余板载外设 | `timer0` / `pwm0` / ... |

开机启动完成后输出 `@VT READY`，并通过串口确认以下 4 条基本命令可用：

```text
vt info          # 架构、核数、RAM/Flash、套件数
vt list          # 列出所有已注册 hal_spec_* / arch_spec 套件
vt seq caps      # 吐出 @VT SEQ_CAPS buf_size=... max_steps=... assert_trap=1
vt fault-check   # 检查跨复位持久化故障槽
```

### 1.4 推荐物理接线（解锁双板主从真实验证）

单板无跳线只能验证 API 状态机与片内 DMA/Flash/Timer 等；要验证真实总线收发、从机时序与内存越界，建议用一块已验证参考板与新板直连 4 组线（共地）：
1. **SPI 对联**：`SCK`、`MOSI`、`MISO`、`CS`（支持双向主从角色互换）。
2. **USART 对联**：`TX ↔ RX` 交叉直连（支持 115200–921600 双向全双工）。
3. **I2C 对联**：`SDA`、`SCL` 直连（需确保有效上拉，支持 100kHz / 400kHz 双向主从）。
4. **硬件微秒同步线（`hal.gpio.sync`）**：1 根 GPIO/EXTI 直连线（空闲下拉为低，用于微秒级双板握手与中途故障注入）。

---

## 2. 芯片物理约束核对（开工前必查）

在跑完整测试前，先对照芯片手册与驱动确认 4 类约束，避免把合理硬件限制误判为测试失败，或把真实驱动 Bug 当成限制放过：

1. **芯片重定义的中断掩码位**：VSF HAL 允许各芯片驱动将 `VSF_*_IRQ_MASK_*` 映射到真实寄存器位。新增或移植外设适配器时，**`VSF_SPEC_OP_IRQ_ENABLE` 在 `arg1 == 0` 时必须自动解析为该外设默认完成中断掩码**，主机侧统一发 `IRQ_ENABLE:0:0`，禁止硬编码芯片位号。
2. **DMA 对齐、长度与零热路径分配**：遵循 VSF HAL 零隐式动态分配原则。若硬件 DMA 对缓冲区对齐或从机传输长度有硬限制（例如 4 字节对齐、长度须为 4 的倍数），驱动必须对非法参数显式返回 `VSF_ERR_INVALID_PARAMETER`（`-8`）而非静默截断或偷偷 `malloc`；测试则拆分为“合法域正向穷举”与“非法域 `EXPECT_ERR:-8:0` 负向拦截 + 立即恢复”。
3. **异步完成中断的真实时机**：Slave TX / Master TX 只有在总线传输真正完成时才允许上报 `TRANSFER_COMPLETE`，严禁在数据刚写入硬件 TX FIFO 时提前报完成（early-CPL）。
4. **逻辑空闲 vs 物理线排空**：例如 UART 在 `START_XFER` 后立即 `CANCEL`，DMA 通道可立刻停止，但移位寄存器中已装入的当前字节仍需约 1 帧时间移出停止位；回放器需先等物理排空（如 `CUSTOM:7:20`）再断言 `EXPECT_BUSY(0)`。

---

## 3. L0–L4 五级递进验收矩阵

按从快到慢、从离线到双板真机的顺序逐级通过：

### L0：离线规约与 Host / QEMU 门禁（改驱动前/后必跑）

- **目标**：验证规约模型无逻辑漏洞、测试框架与脚本自身无回归。
- **执行命令**：
  ```bash
  # 1. Host 全量规约套件 + Runner 单元 + 参数 Fuzzer + 实时 Quint ITF 回放
  ctest --test-dir <host_build_dir> --output-on-failure

  # 2. Quint TLC 有界穷举（含外设合约、变异体击杀与 mcu_boot_reset 启动复位规约）
  python test/spec/scripts/spec_regress.py test/spec/manifests/hal.yml \
      --repo-root . --only "mcu_boot_reset,spi,usart,i2c,dma"
  ```
- **通过判据**：CTest 4/4 全绿；TLC 所选条目 100% 符合预期（`pass` 全过、变异体与见证全触发 `violation`）。

### L1：单板基础、启动复位与负向断言验收

- **目标**：验证新板基础启动布局、跨复位持久化、全部片内外设静态规约及负向断言捕获。
- **执行项**：
  1. `vt seq caps`：确认 `buf_size >= 256`、`assert_trap=1`。
  2. `vt run arch_spec`：通过 `boot_reset_persist_cold_vs_warm`、`boot_reset_handover_hygiene`、`boot_reset_mid_xfer_recovery` 及 SysTimer 漂移/抢占检查。
  3. `vt run hal_spec_*`：跑全量板载套件（`dma`, `spi`, `usart`, `i2c`, `timer`, `pwm`, `flash`, `gpio`, `exti`, `wdt`, `rtc`, `adc`, `dac`, `rng`），确认含 `negative_null_and_invalid_args` 在内 `fail=0, fault=0`（无意外重启；不支持的功能应为合理 `SKIP`）。
  4. **连续复合复位验收**：至少执行 3 轮 WDT 复位 + 3 轮硬复位（冷/引脚复位），验证每次重启后复位源准确、持久化槽存活且单次消费不循环、重启后立即执行外设套件全通过。

### L2：单板真机有界穷举 + 随机模糊 + 实时 Quint ITF 回放

- **目标**：在真实硅片上用 Guard Canary（前后 16B `0xC3` 哨兵）与逐字节校验排查边界长度与 DMA 尾部越界。
- **执行命令**（将 `<board_bridge>` 替换为你的串口桥接命令）：
  ```bash
  # 1. 有界穷举：1..65B 逐字节 + 2^k±1 稀疏至 buf_size-16（自动查询板端 caps）
  python test/spec/scripts/vsf_param_fuzzer.py \
      --cmd-bridge "<board_bridge>" --real-hw --auto-caps \
      --mode dense --domain dma --inst dma1

  # 2. 覆盖率引导随机模糊浸泡（若目标 DMA 仅支持 4B 对齐则加 --no-unaligned）
  python test/spec/scripts/vsf_param_fuzzer.py \
      --cmd-bridge "<board_bridge>" --real-hw --auto-caps \
      --mode cov --domain usart --inst usart3 --iters 100 --seed 42

  # 3. 实时 Quint ITF 轨迹直接驱动真机回放
  python test/spec/scripts/quint_itf_to_vt_seq.py \
      --cmd-bridge "<board_bridge>" --real-hw --irq-mask 0 \
      --domain usart --inst usart3 \
      --quint-spec test/spec/quint/hal/usart/usart_contract.qnt \
      --main usart_contract --seeds 5
  ```
- **通过判据**：`dense` 与 `cov` 全部 PASS（零数据错、零 Guard Canary 踩踏）；实时 ITF 多随机种子全部 PASS。

### L3：双板物理总线主从全双工穷举 + 随机浸泡 + 双板 ITF 回放

- **目标**：用真实物理线验证**双端数据一致性、主从角色互换、负向非法参数拦截与硬件同步**。
- **必测覆盖清单**：
  1. **硬件微秒同步（`hal_spec_gpio_sync`）**：正向与 `swap_roles` 反向各跑通 `one_way` 与 `turnaround`（4/4 PASS）。
  2. **双板 SPI 主从**：
     - 方向 A（参考板主 ↔ 新板从）与方向 B（新板主 ↔ 参考板从）：有界穷举 `1..65B` + `127/128/129/239/240B`（受硬件 4B 倍数限制的从机则按 4B 步进穷举合法域，并对 `1/3/7/15/33B` 用 `EXPECT_ERR:-8:0` 验证负向拦截 + 立即 16B 恢复）。
     - 50 轮随机角色互换 + 随机长度浸泡。
  3. **双板 USART 双向**：
     - 115200 波特率 `1..65B` 逐字节 + 稀疏至 `240B`；921600 高速边界 `1..240B`；50 轮多波特率（`115200/230400/460800/921600`）随机方向浸泡。
  4. **双板 I2C 主从**：
     - 主写→从收 `1..33B` 逐字节 + `63/64/65/127/128B` @100kHz；
     - 主读←从发 `1B/2B/>=3B` 及 FIFO 边界（`7/8/9/15/16/17/31/32/33/64B`）@100kHz & 400kHz；
     - 无应答地址 NACK（如 `0x77`）+ 立即恢复传输；
     - 双向主从角色互换 + 30 轮随机浸泡。
  5. **双板实时 Quint ITF 自动拆分回放**：使用 `quint_itf_to_vt_seq.py` 中的 `translate_dual_spi_link_itf`、`translate_dual_i2c_link_itf`、`translate_dual_usart_link_itf` 将实时 `.itf.json` 拆分为 Master/Slave 两路序列在物理线上直接回放。

### L4：传输中途非优雅复位与总线恢复验收

- **目标**：验证新板在活跃通信中途发生突发硬复位或 WDT 复位、且**对端芯片不重启**时，系统能自动恢复总线不锁死。
- **验收流程**：
  1. 复位前先在双板物理线上跑通 `SPI 16B` + `I2C 写 16B` + `I2C 读 16B`。
  2. 通过调试器/硬复位引脚对新板执行突发复位（保持对端芯片在线不复位）。
  3. 等待新板重启吐出 `@VT READY` 后，立即再次执行 `SPI 16B` + `I2C 写 16B` + `I2C 读 16B`。
- **通过判据**：复位前后双端逐字节校验与 Guard Canary 100% PASS，无 I2C SDA 锁死、无残留 DMA 脏写。

---

## 4. 真机移植高频踩坑速查表

| 现象 | 常见根因 | 排查与修法 |
|---|---|---|
| `vt seq` 在 Host Mock 全绿，上真板 `WAIT_CB` 超时（`cb_cnt=0`） | 芯片重定义了 `VSF_*_IRQ_MASK_CPL` 位号，主机脚本硬编码了旧位号 | 外设适配器实现 `IRQ_ENABLE(0)` 默认完成掩码，主机侧统一传 `--irq-mask 0` |
| I2C 主机读从机总是收到 NACK，而从机侧却瞬间报 PASS | 从机 TX 驱动在写入硬件 TX FIFO 时就同步触发了 `SLAVE_TRANSFER_COMPLETE`（early-CPL），随后被 `disable/fini` 卸载 | 将从机 TX 完成中断延后至总线读事务真正完成回调（例如 IDF v6 `i2c_slave_v2` 的 `on_request`） |
| 双板 SPI 从机 `vt seq` 跑成双端都收全 `0x00` | `vt role slave` 单独发送后被下一条 `vt seq begin` 重置回默认 `master` | 在 `vt seq begin ... role=slave` 的 kv 参数中显式携带 `role=slave` |
| UART `CANCEL` 后立刻 `EXPECT_BUSY(0)` 报 `actual=1` | DMA 已停但硬件移位寄存器仍在移出当前字节最后 1 帧（115200 下约 `87µs`） | 在 `EXPECT_BUSY(0)` 前插入物理排空等待（`CUSTOM:7:20`） |
| 开启 `VSF_TEST_CFG_ASSERT_TRAP` 后负向用例仍死机触发 WDT | `vsf_trace.c` 或板级自定义 `VSF_ASSERT` 未在中止前调用 `vsf_test_on_assert_fail()` | 检查 `vsf_usr_cfg.h` 宏定义与 `vt seq caps` 返回的 `assert_trap=1` |
| 115200 无流控串口连续发大量 `vt seq add` 偶发 `invalid step token` | 串口 RX 丢 1 字节导致 token 截断 | 使用 `vsf_param_fuzzer.py` 内置帧级重试（`retries=2`，出错先发 `vt seq abort` 再重传） |

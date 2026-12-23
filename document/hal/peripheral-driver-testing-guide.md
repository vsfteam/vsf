# 做好一个芯片的外设驱动后，怎么选定测试范围、怎么逐层跑测试（含 Quint ITF 实板轨迹重放全解）

当你完成一款芯片的 VSF HAL LV0 外设驱动（例如 `gpio`、`spi`、`i2c`、`usart`、`dma`、`flash` 等）后，最容易踩的坑不是“完全不测”，而是**测试选型失衡**：要么只写几个 Happy-Path 用例在板子上点亮就以为收工，要么把本可在宿主机秒级拦截的指针/状态机问题拖到真板排障，或者对纯寄存器外设硬套不适用的流式工具。

本文给出一套可直接落地的**选型决策表**、**L0–L4 五层测试金字塔**（重点拆解 **Quint ITF 实板轨迹重放**的端到端原理与接法）、**Copy-Paste 实操命令清单**与**常见防误区检查表**。

> 相关底层文档：
> - 新板最小接入与双板物理接线：[新板/新芯片移植与分级验收指南](../board_porting_and_verification_guide.md)
> - HAL 3-Tier 规约测试框架：`test/spec/README.md`
> - HAL Quint 形式化规约与契约总览：`test/spec/quint/hal/README.md`
> - Clang AST 多域静态门禁：`script/qa/README_zh.md`

---

## 一、快速决策表：按外设类型选定测试范围

不同外设的硬件形态（是否带缓冲区/DMA、是否需要物理引脚回环或对端从机、是否触发片内复位或不可逆擦写）决定了**每层该跑什么**。下表按 VSF HAL 支持的 18 类外设分组给出执行策略（`必做` / `推荐` / `不适用`）：

| 外设分类 | L0 静态与模板编译 | L1 宿主单测与公共组件回归 | L2 C 源码形式化验证（CBMC / ACSL WP） | L3 Quint 规约 + ITF 轨迹重放 | L4 真板单板 HIL 与双板对测 | 选型关键说明 |
|---|---|---|---|---|---|---|
| **GPIO / EXTI** | **必做** | **必做**<br>（`exti_gpio_diff`、`test_exti_gpio`） | **推荐**<br>（`vsf_hal_gpio_exti` CBMC） | **推荐**<br>（`gpio` / `exti` Quint + `hal_spec_gpio`/`exti`） | **必做（单板回环）**<br>推荐双板 `hal_spec_gpio_sync` | 无 DMA 缓冲，不适用 Guard Canary 越界扫射；真板须验证上下拉、复用切换与真实边沿中断触发 |
| **Timer / PWM / RTC / WDT** | **必做** | **必做**<br>（`test_hal_unit_*`、`test_hal_spec_all`） | **推荐**<br>（如 `system_rtc` / `eva_rtc` WP+Eva） | **推荐**<br>（Quint `hal.yml` + 静态 `vt` 用例） | **必做（单板 HIL）**<br>WDT 需独立复位用例 | 无流式 DMA 收发缓冲；`WDT` 硬复位与 `RTC` 掉电域不能混入普通单次回归，`arch_spec` 墙钟核验定时精度 |
| **USART / SPI / I2C** | **必做** | **必做**<br>（`fifo2req_*`、`mrequest_i2c`、`multiplex_*` + ASan/TSan） | **必做**<br>（`vsf_hal_spi_gpio_cs`、`vsf_hal_usart_fifo2req` CBMC；`fifo2req_*`/`i2c_request` WP） | **必做（单机 + 双机）**<br>（`quint_itf_to_vt_seq.py`：`spi`/`usart`/`i2c` 及 `*_link`） | **必做（自环 + 双板主从互换）** | **核心高风险域**：同时存在状态机、FIFO/DMA 边界、非对齐偏移、ISR 完成时序与主从时序竞争，**五层必须全覆盖** |
| **DMA** | **必做** | **必做**<br>（`test_hal_spec_all`、`dma_cyclic_coherency`） | **推荐**<br>（通道分配/参数校验 WP/CBMC） | **必做**<br>（`dma_contract.qnt` + `quint_itf_to_vt_seq.py --domain dma`） | **必做（单板 M2M + 外设联动）** | 必测 1..65B 边界、非对齐（或 `--no-unaligned` 负向拒收）、Guard Canary 踩踏、多通道并发与 `cancel` 后计数清零 |
| **Flash** | **必做** | **必做**<br>（`test_flash`、`test_spi_nor_flash`、`hal_spec_flash`） | **推荐**<br>（区域边界/对齐校验） | **必做（宿主 Mock + 受控安全扇区）** | **必做（锁定安全扇区 + 擦除预算）** | **高危不可逆操作**：必须实现 `vsf_board_get_flash_test_region()` 避开代码区，并受 `vsf_spec_flash` 单用例/会话擦除次数上限约束 |
| **ADC / DAC / RNG** | **必做** | **必做**<br>（`test_hal_unit_*`、`test_hal_spec_all`） | **按需**<br>（如有纯 C 校准/换算逻辑则必做） | **推荐**<br>（`hal.yml` 规约 + `hal_spec_*`） | **必做（单板 HIL / ADC↔DAC 环回）** | RNG 关注真随机熵与非全零/重复检验；ADC/DAC 重点在真板采样/输出精度与 DMA 连续扫描触发 |
| **USB / ETH / SDIO** | **必做** | **必做**<br>（`test_hal_unit_*`、`test_hal_spec_all`、`test_eth`） | **按需**<br>（描述符/帧长边界建议做 CBMC） | **推荐（协议/控制面规约）**<br>`vt seq` 流式重放 **不适用** | **必做（真实主机枚举 / 网卡发包 / 实体卡读写）** | 协议栈复杂且依赖外部主机/PHY/SD 卡物理交互，L3 以 `spec_regress.py` 控制面规约为主，L4 必须走真机物理联调 |

> **如何理解“不适用”**：不是偷懒跳过，而是避免把工具套错层。例如 `GPIO` 没有长度参数和 RX 缓冲区，`quint_itf_to_vt_seq.py` 的长度边界具体化与 Canary 填充对它无意义；`WDT` 触发真芯片复位会打断串口连接，必须放在支持跨复位持久化槽（`vsf_test_persist`）的 L4 专测中执行。

---

## 二、五层测试金字塔：每层测什么、抓什么 Bug、不抓什么 Bug

```mermaid
flowchart TB
    L4["L4 真板单板 HIL 与双板对测\n(物理时序 / 引脚电平 / 真实从机 / 复位恢复)"]
    L3["L3 Quint 规约 + ITF 轨迹重放\n(Eliminate Spec-to-Test Drift + 硬件边界 + Canary)"]
    L2["L2 C 源码形式化验证 (CBMC + ACSL WP/Eva + 负例变异)\n(无界/有界数学证明 + 并发抢占 + 溢出/空指针)"]
    L1["L1 宿主单测与公共组件回归\n(test_hal_unit_all / test_hal_spec_all / ASan+TSan / c_mutate)"]
    L0["L0 静态与编译检查\n(clang-qa / hal_test.py / test_test_quality_gate.py)"]

    L0 --> L1 --> L2 --> L3 --> L4
```

原则：**能被低层拦截的 Bug 绝不留到高层**；每往上走一层，只验证低层**物理盲区**里的东西。

### L0：静态与编译检查

1. **测什么**
   - **Clang 宏展开后 AST 门禁**（`script/qa/run_qa.py` + `.clang-qa.json`）：针对 `hal_driver` 域同时运行 `clang-tidy` 与 `clang-query`（并由 `test/qa/test_qa.py` 做门禁自测）。
   - **模板一致性与跨编译检查**（`test/hal_test/hal_test.py`、`script/hal/check/compare_template.py`）：验证芯片驱动与 VSF HAL 模板头文件/结构定义对齐，确保能通过 ARM GCC 编译。
   - **测试代码自身质量门禁**（`test/qa/test_test_quality_gate.py`）：扫描 `test/**/*.c`，强制单文件 `<= 800` 行、单测试函数 `<= 120` 行、**零“0 断言测试函数”**（只降不升 + `STALE` 报错）。
2. **抓什么 Bug**
   - 藏在多层宏里的禁用 API（如 `malloc`、`printf`、`vTaskDelay`）与 `bugprone-assert-side-effect`。
   - **非 FIFO 硬件轮询无超时死等**（`non-fifo-hw-wait`、`unbounded-wait`）、驱动内使用可变 `static` 全局变量破坏多实例安全（`hal-mutable-static`）、变长数组（`vla-forbidden`）、ISR 内调阻塞 RTOS API（`isr-blocking-rtos-api`）、空条件语句（`empty-conditional`）、`.c` 内私写 `extern` 原型（`extern-prototype-in-c`）、`irq_clear` 错把输入掩码原样回显等。
   - 仅调用函数却不写任何断言的“假绿测试”。
3. **不抓什么 Bug**
   - 不做深层路径敏感数据流/硬件时序推理；无法发现寄存器位号填错、DMA 长度少 1 字节、或异步回调时序错误。

### L1：宿主单测与公共组件回归

1. **测什么**
   - **Unit 模板实例化层**（`test/unit/hal/` → `test_hal_unit_all`）：验证 18 类外设 `<periph>_template.inc` 宏展开、默认能力字段与结构体布局。
   - **Module Spec 契约层**（`test/module/hal/spec/` → `test_hal_spec_all`、`test_spec_runner_unit`）：基于 `VSF_SPEC_STEP_*` 声明式步骤表和宿主 Mock 驱动（`mock/hal_spec_mock_driver.c`），检查生命周期（`init`/`enable`/`disable`/`fini`）、中断掩码隔离、`cancel` 幂等性与无残留回调。
   - **Common 组件与差分回归层**（`test/module/hal/common_regression/`、`test/spec/diff/hal/`）：验证 `fifo2req_spi`、`fifo2req_usart`、`mrequest_i2c`、`multiplex_spi`、`multiplex_i2c`、`exti_gpio`、`gpio_cs_spi` 等上层适配代码。
   - **跨进程虚拟总线与故障恢复**（`test/integration/hal/` → `test_hal_integ_all`、`test_hal_simbus_dual`、`test/module/hal/fault_recovery/`）。
   - **动态检测与变异测试**：编译时打开 `-DVSF_HAL_TEST_SANITIZERS=ON`（ASan + UBSan）、`-DVSF_HAL_TEST_TSAN=ON`（TSan 查多线程/ISR 竞态），以及 `test/spec/scripts/c_mutate.py` 源码单行变异验证单测断言有效。
2. **抓什么 Bug**
   - 状态转换违反 VSF HAL 契约（如未 `disable` 就热 `re-init` 后遗留旧 `irq_mask`、`cancel` 返回后仍触发延迟回调）。
   - 公共适配层队列头尾指针错位、缓冲区越界写（ASan 立即捕获）、多核/线程并发访问缺锁（TSan 捕获）。
   - 有符号溢出、未对齐内存访问、空指针解引用（UBSan 捕获）。
3. **不抓什么 Bug**
   - 宿主机 Mock 无法模拟真实芯片时钟门控遗漏、DMAMUX 请求号填错、芯片重定义 `VSF_*_IRQ_MASK_*` 位号、物理总线信号反射与从机预装载延迟。

### L2：C 源码形式化验证（CBMC + Frama-C ACSL WP/Eva + 负例变异）

1. **测什么**
   - **CBMC 有界模型检验**（`test/spec/cbmc/run_all.py` + `test/spec/cbmc/manifest.json`）：使用 `arm-none-eabi-gcc` 预处理（支持 `vsf_cpp_plooc.py` 展平 PLOOC 匿名结构体），开启 `--unwinding-assertions --slice-formula --sat-solver cadical`，对有限步长内的指针合法性、数组下标、整数溢出与并发抢占进行穷举证明（例如 `hal` 组的 `vsf_hal_gpio_exti`、`vsf_hal_spi_gpio_cs`、`vsf_hal_usart_fifo2req`、`vsf_hal_core_dispatch`）。
   - **Frama-C 34.0 ACSL WP 与 Eva**（`test/spec/acsl/run_wp.py` + `test/spec/acsl/manifest.json`）：
     - `WP` 模式（`-wp -wp-rte`）：用 `qed,alt-ergo,z3` 对数学契约（`requires` / `ensures` / `assigns` 帧条件）和运行时错误（RTE）做**无界**演绎证明（不依赖循环展开上限）；
     - `Eva` 模式（`-eva`）：做全路径抽象解释值域分析，确认零告警与可达区间符合预期。
     - **ACSL 卫生约束**：`run_wp.py` 自动执行 `_check_source_hygiene()`，禁止在非 HAL `.c`/`.inc` 中内联写 `/*@`，复杂规约集中放 `.acsl`（Plan 2）。
   - **负例变异证明（防空洞证明）**：`test/spec/acsl/manifest.json` 每个核心单元都配有 `mutants`（如删掉 `memset` 清零、删掉 `irq_disable`），`run_wp.py` 必须验证注入变异后 WP/Eva **至少有 1 条 goal 失败（`expect_kill=True`）**，否则报错退出。
2. **抓什么 Bug**
   - 单测随机输入很难碰到的极小概率边界（如 `uint16_t` 长度回绕、某冷门错误分支遗漏复位 `rx_transferred_count` 或遗漏关中断）。
   - 并发/抢占下的双重分配、状态撕裂与越界访问。
3. **不抓什么 Bug**
   - 真实外设寄存器写入后的硬件物理反应（除非对寄存器行为建立完整抽象模型）；如果前置 `requires` 写得过强、假定了调用方不满足的条件，实际运行仍会在边界外出错。

#### 写好一个外设驱动后，L2 具体怎么做？（分两种情况）

完成驱动编码后，先按**是否直接读写物理芯片 MMIO 寄存器**分流，再按对应路径落地 L2 形式化验证：

- **情况 A：通用 HAL 驱动 / 适配层（无硬件 MMIO 地址，如 `fifo2req_spi`、`mrequest_i2c`、`usart_stream`）**
  按 3 步接线即可：
  1. **编写 CBMC 壳子（`test/spec/cbmc/hal/<periph>/<name>_cbmc.c`）**：参考 `vsf_hal_usart_fifo2req_cbmc.c`，通过 `-DVSF_<PERIPH>_CFG_PREFIX=mock` 把底层 HAL 接口 stub 成内存结构体 + `__CPROVER_nondet_*`（模拟任意返回码、FIFO 吞吐量与中断触发），直链真实上层适配 `.c`（如 `fifo2req_spi.c`、`mrequest_i2c.c`、`usart_stream.c`），用 `__CPROVER_assert` 断言状态机迁移、回调转发、计数累加与取消回滚。
  2. **登记 `test/spec/cbmc/manifest.json`**：在 `"harnesses"` 数组新增一条配置（指定 `"group": "hal"`、`"sources"`、`"flags"`、`"unwind"`、`"cfg": "hal"` 及必要的 `"lower_plooc": true`）。
  3. **运行 `run_all.py` 并做撤回修复负例自测**：执行 `python3 test/spec/cbmc/run_all.py --group hal --case <name>` 确认 `PASS`；随后**故意撤回 1 条核心保护或修复逻辑**（如删去取消后清 `tx_active` 或错算偏移），重跑同一条命令，确认必须报错 `FAIL`（`VERIFICATION FAILED`），再恢复代码，杜绝“空真通过”。

- **情况 B：具体芯片寄存器 LV0 驱动（如 `AT32F402_405/common/flash/flash.c`、`RP2040/rtc/rtc.c`）**
  1. **划清物理与逻辑边界**：真实硬件时序、时钟门控、总线信号完整性与物理中断触发交给 **L3（真板 ITF 重放）** 和 **L4（实板 HIL）**；**地址偏移、页/扇区对齐、越界保护、分频系数、数值换算与驱动内部状态机**不要等到上板再查，直接在宿主 L2 用 **`static <reg_type> fake_reg = {0};`** 替换物理 MMIO 基址指针，就能直接跑 **CBMC** 或 **Frama-C WP/Eva**！
  2. **最小 `fake_reg` CBMC 壳子模板（≤ 25 行，直接对应 `AT32F402_405` Flash 驱动）**：
     ```c
     #include "hal/vsf_hal.h"
     extern uint32_t __CPROVER_nondet_u32(void);
     static flash_type fake_reg = {0}; /* 用内存结构体替换物理 MMIO 基址 */

     int main(void) {
         vsf_hw_flash_t flash = { .reg = &fake_reg, .addr = 0x08000000u, .size = 256u * 1024u };
         uint32_t off = __CPROVER_nondet_u32(), sz = __CPROVER_nondet_u32();
         __CPROVER_assume((off & 0x7FFu) == 0u && (sz & 0x7FFu) == 0u);
         __CPROVER_assume(off <= flash.size && sz <= flash.size - off);

         fake_reg.sts_bit.obf = __CPROVER_nondet_u32() & 1u;
         vsf_err_t err = vsf_hw_flash_erase_multi_sector(&flash, off, sz);
         if (fake_reg.sts_bit.obf) {
             __CPROVER_assert(err == VSF_ERR_BUSY, "busy reg must return VSF_ERR_BUSY");
         } else {
             __CPROVER_assert(err == VSF_ERR_NONE, "idle erase succeeds");
             __CPROVER_assert(fake_reg.addr == flash.addr + off, "reg->addr matches offset");
         }
         /* 负例校验：若撤回驱动中 obf 判忙或偏移相加逻辑，CBMC 必须报 VERIFICATION FAILED */
         return 0;
     }
     ```
  3. **撤回修复负例校验**：登记到 `test/spec/cbmc/manifest.json`（或配合 `test/spec/acsl/manifest.json` 的 `mutants`）跑通后，临时撤回驱动中的一条关键校验（例如注释掉 `if (reg->sts_bit.obf) return VSF_ERR_BUSY;` 或改错 `reg->addr` 偏移），确认 CBMC 立即击杀该变异（`VERIFICATION FAILED`）后再还原代码。

---

### L3：Quint 规约 + ITF 轨迹重放（重点全解）

L3 的核心目标是解决传统测试最大的痛点——**“测试照着有 Bug 的驱动一起写偏了”（Spec-to-Test Drift）**，并用最小的抽象状态机自动驱动出**真实硬件高危边界序列**。

```mermaid
flowchart LR
    QNT["1. Quint 权威规约 (.qnt)\n(test/spec/quint/hal/<p>/*.qnt)"]
    TLC["spec_regress.py\n(TLC / Apalache + 变异体击杀)"]
    ITF["2. 生成 ITF 轨迹 JSON\n(quint run --out-itf)"]
    TRANS["3. quint_itf_to_vt_seq.py\n(边界长度具象化 + 非对齐偏移 + 负向域 + 主从拆分)"]
    HOST["4a. 宿主 Mock 回放\n--bin test_hal_spec_all\n(含 EXPECT_CPL_EVENT)"]
    HW["4b. 真板实测回放\n--cmd-bridge ... --real-hw\n(真实硬件 IRQ + 移位寄存器排空)"]
    CANARY["5. 固件侧 vsf_spec_runner\n(Guard Canary 0xC3 + cov_bitmap 覆盖统计)"]

    QNT --> TLC
    QNT --> ITF --> TRANS
    TRANS --> HOST --> CANARY
    TRANS --> HW --> CANARY
```

#### 3.1 ITF 轨迹是什么？怎么从 `.qnt` 生成？

- **Quint 规约（`.qnt`）** 定义了外设驱动允许的合法状态转移、并发交错、异步 `cancel` / `disable` 缓冲所有权释放规则，以及非法参数拒收规则（如 `spi_contract.qnt`、`usart_contract.qnt`、`dma_contract.qnt`、`i2c_master_contract.qnt` 和双端链路规约 `spi_master_slave_link.qnt`、`i2c_master_slave_link.qnt`、`usart_duplex_link.qnt`）。
- 在修改代码或规约后，先用 `test/spec/scripts/spec_regress.py` 跑 TLC / Apalache 验证规约自身不变式成立、活性成立、且全部规约变异体被击杀。
- **ITF（Informal Trace Format）轨迹**是 Quint 模型执行器按指定随机种子探索状态机后导出的 JSON 轨迹文件：
  ```bash
  quint run test/spec/quint/hal/spi/spi_contract.qnt \
      --main=spi_contract --invariant=invInductive \
      --max-samples=1 --max-steps=20 --seed=42 \
      --out-itf=spi_trace.itf.json
  ```
  轨迹里包含一个 `states` 数组，记录每一步的抽象状态快照（例如 `life: "enabled"`, `reqState: "active"`, `reqCount: 2`, `lastReject: false`, `txnId: 1`）。

#### 3.2 怎么把抽象小参数具象化为真实硬件边界、非对齐偏移与 Canary 守卫？

在 Quint 中为了避免状态空间爆炸，传输长度 `reqCount` 通常只符号化为 `{1, 2}`。直接把 `1` 或 `2` 喂给 C 驱动无法发现 FIFO/DMA 边界 Bug。`test/spec/scripts/quint_itf_to_vt_seq.py` 在翻译 ITF 轨迹时完成了 5 步关键转换：

1. **状态迁移识别**：对比相邻两帧 `states[i-1]` 与 `states[i]`：
   - 生命周期跃迁（`uninit ↔ inited ↔ enabled`）→ 生成 `INIT` / `ENABLE` / `DISABLE` / `FINI` + `EXPECT_ERR:0:0`；
   - 传输启动（非 `active → active`）→ 生成 `START_XFER`；
   - 正常完成 vs 中途取消（`active → done_cpl` vs `cancelled`）→ 生成 `WAIT_CB` + `EXPECT_DATA` / `EXPECT_TX_CNT` + `EXPECT_BUSY(0)` 或 `CANCEL` + `EXPECT_BUSY(0)`；
   - 硬化规约中的负向拒绝跃迁（`lastReject: false → true`）→ 生成对应负向参数拒收步（`CUSTOM:11:0` for SPI、`CUSTOM:94:0` for USART、`CUSTOM:6:0` for DMA、`CUSTOM:12:0` for I2C）并断言返回状态干净；
   - 末尾自动补齐干净退场（若仍在传则先 `CANCEL`，再恢复偏移 `0` 并 `DISABLE`/`FINI`），确保不污染下一条轨迹。
2. **抽象长度具象化（Concretization）**：
   - 调用 `_pick_concrete_len()`，根据随机种子把抽象 `reqCount` 映射到真实硬件高危边界集合：
     - 通用边界：`BOUNDARY_LENGTHS = (1, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65)`
     - I2C 边界：`I2C_BOUNDARY_LENGTHS = (1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65)`（额外覆盖 I2C 控制器常见 1B/2B/≥3B 分支）
   - 精准踩中字节、半字、4B 字对齐，以及 8B / 16B / 32B / 64B FIFO 临界点（`F-1, F, F+1`）。
3. **非对齐缓冲偏移注入**：
   - 在支持非对齐内存的平台上，自动随机注入 `off ∈ {0, 1, 2, 3}`（如 SPI 发 `CUSTOM:6:<off>`、DMA 发 `CUSTOM:4:<off>`），验证驱动/DMA 在非 4 字节对齐首地址下不产生 HardFault 或首尾字节丢失。
   - 若目标芯片 DMA 硬件严格要求 4 字节对齐，加 `--no-unaligned` 保持 `off=0`（并通过独立负向用例验证非对齐入参返回 `VSF_ERR_INVALID_PARAMETER`）。
4. **Guard Canary 守卫（抓 1 字节尾部踩踏的利器）**：
   - 固件侧 `source/component/test/vsf_test/vsf_spec_runner.c` 在每次执行 `VSF_SPEC_OP_START_XFER` 或 `VSF_SPEC_OP_FLASH_READ` 前，都会先把整块 `state->rx_buf` 全部填成哨兵字节 `0xC3`（`VSF_SPEC_RX_CANARY_BYTE`），并置位 `rx_canary_armed = 1`。
   - 到 `EXPECT_DATA` 步骤时，不仅对比有效载荷 `[off .. off + len)` 是否等于期望数据，还会逐字节扫描：
     - **前置哨兵区** `[0 .. off)` 是否全为 `0xC3`；
     - **后置哨兵区** `[off + len .. min(VSF_SPEC_BUF_SIZE, off + len + 16))` 是否全为 `0xC3`。
   - 只要 DMA 多写了 1 字节、或者驱动在非对齐偏移下算错了写回位置，立即报 `leading/trailing canary clobbered` 失败！
5. **双机对偶轨迹自动拆分**：
   - 对于 `spi_master_slave_link.qnt`、`i2c_master_slave_link.qnt`、`usart_duplex_link.qnt`，脚本按 `txnId` 自动把一条全局协同轨迹拆成 `(master_steps, slave_steps)` 两路 `vt seq`（`role=master` 与 `role=slave`），并在 `--real-hw` 下插入 `SIGNAL_PEER` / `WAIT_PEER` 硬件同步线握手。

> 补充工具：
> - 若需要静态把某条 `.itf.json` 固化进 C 源码回归套件，可用 `python3 test/spec/scripts/gen_hal_tests.py --itf trace.itf.json --periph spi --case itf_trace_0` 生成 `vsf_spec_step_t[]` 表。
> - 若针对 `mrequest_i2c` 或 PC SimBus 双端 C 驱动做直接无 `vt seq` 差分重放，可使用 `test/spec/scripts/itf_replay.py`（配合 `test/spec/diff/hal/` 下的 `vsf_*_diff` 与 `vsf_mrequest_i2c_itf_replay`）。
> - 若要对已知可疑传输长度做穷举与最小复现缩减，可配合 `test/spec/scripts/vsf_param_fuzzer.py`（支持 `equiv` 等价类、`dense` 1..65B+2^k±1 密集扫描、`cov` 覆盖率引导模糊及失败自动 Delta-Shrinker 缩减到单笔传输）。

#### 3.3 宿主 `--bin` vs 真板 `--cmd-bridge` 怎么跑？

`quint_itf_to_vt_seq.py` 对宿主机和真实开发板共用同一套 `vt seq` 线协议（`VSF_SPEC_SEQ_WIRE_VERSION=2`：每步 8 字节小端结构 + CRC16-CCITT 校验，防止传输错位），仅在运行入口和硬件适配标志上区分：

| 维度 | 宿主 Mock 模式（`--bin`） | 真板实测模式（`--cmd-bridge ... --real-hw`） |
|---|---|---|
| **执行目标** | 宿主编译产物 `test_hal_spec_all --shell` | 真实 MCU 上的 `vsf_test` 控制台（已挂载 `vsf_spec_seq_mount()`） |
| **事件触发方式** | 默认生成 `EXPECT_CPL_EVENT` / `INJECT_ERR_EVENT` 由 Mock Hook 注入中断 | 加 `--real-hw` 自动省略 Mock 事件步，由真实芯片硬件中断触发回调 |
| **IRQ 掩码参数** | 按 Mock 默认或显式指定 | 建议传 `--irq-mask 0`，让板级适配器在 `VSF_SPEC_OP_IRQ_ENABLE` 收到 `0` 时自动解析芯片默认完成掩码 |
| **物理排空保护** | 无需物理排空 | 如 USART 在 `WAIT_CB` / `CANCEL` 后、`EXPECT_BUSY(0)` 前自动插入 `CUSTOM:7:20` 等待移位寄存器移完最后一帧 |

**真板 `--cmd-bridge` 的三种常见物理接法**：

`--cmd-bridge "<命令>"` 的设计非常纯粹：**只要这个外部命令能从标准输入（stdin）读取 `vt seq ...` 文本行、送到目标板 `vt` 控制台，并把板端吐出的 `@VT ...` 响应打印到标准输出（stdout）后退出（读到 `quit` 结束）**，就可以直接驱动真实硬件。

1. **UART 串口桥接（最通用）**：
   - 将板载调试串口（推荐 115200 或更高波特率，无流控时由 `run_vt_seq_on_cmd` 内置 `retries=2` 自动兜底：仅当串口丢字节触发 `ERROR: seq invalid step token` 或 `ERROR: seq crc mismatch` 时才发 `vt seq abort` 重传，遇到真实 `@VT FAIL` / `@VT FAULT` 绝不重试）封装为一个小 Python 桥接脚本，逐行读写串口直到收到 `@VT DONE` 或 `quit`。
2. **USB-CDC 虚拟串口桥接**：
   - 若芯片启用了 USB-CDC ACM 控制台，同样按串口桥接方式对接，优势是带宽高、无波特率晶振分频误差、大批量 `dense` 扫射几乎零丢包。
3. **SWD SRAM 邮箱桥接（零 Flash 占用 / 无空闲串口场景）**：
   - 当被测板物理引脚紧张（无多余 UART 引出），或采用“OpenOCD / pyOCD 直接将测试镜像加载进 SRAM 运行、零 Flash 擦写”的工作流时，可在目标固件与主机调试器之间约定一块固定地址的 **SRAM 邮箱结构**（包含 Magic、主机→板端命令环形缓冲、板端→主机 `@VT` 响应环形缓冲与读写指针）。
   - 主机端用 Python + OpenOCD/pyOCD 通过 SWD 轮询读写该邮箱，向外同样呈现 stdin/stdout 文本流给 `--cmd-bridge`。这样无需接串口线，也能以完整线协议回放任意 Quint ITF 轨迹。

#### 3.4 `cov_bitmap` 怎么看？

每次 `vt seq` 用例执行完毕，`source/component/test/vsf_test/vsf_spec_runner.c` 都会在末尾通过 `@VT METRIC` 输出一行 64 位状态边覆盖位图：

```text
@VT METRIC suite=seq case=0 name=cov_bitmap val=0x000000001a408c15
```

它的计算逻辑是：每执行一个 `step`，把 `(执行前状态位 prev_bits, step->op, 执行后状态位 next_bits)`（编码了 `inited`、`enabled`、`xfer_active`、`busy`、`last_err != VSF_ERR_NONE`）哈希折叠映射到 64-bit `cov_bitmap` 的第 `0..63` 位上。

- 脚本结束后输出的 `cov_edges=<N>`（来自 `parse_cov_bitmap(out).bit_count()`）表示本次回放**实际覆盖了多少条不同的状态迁移边**。
- **怎么判读**：
  - `cov_edges == 0` 或极小（如只有 2~3 位）：说明用例可能在 `INIT`/`ENABLE` 阶段就早退或跳过，后续传输和取消路径完全没跑到；
  - 增加 `--seeds` 数量（如 `3 → 10`）时，观察 `cov_edges` 是否上升或稳定在高位，可验证随机种子是否真正探索了 `active → cancel`、`enable → disable`、`err → recover` 等交叉路径。

#### 3.5 ITF 重放能抓什么 Bug vs 不能替代什么？

- **擅长抓的 Bug**：
  - 状态机非法转移漏拦截 / 合法转移误报错（如 `cancel` 后立即重传报 `BUSY`、热 `re-init` 未重置内部状态）；
  - FIFO / DMA 边界长度（`1, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65`）偶发丢尾字节或卡死不回调；
  - 非对齐地址访问触发 HardFault 或偏移错位；
  - DMA/ISR 越界写 1 字节踩踏 Guard Canary；
  - 主从协议对偶分歧（Master 认为完成但 Slave 卡在忙态）。
- **不能替代的物理验证**（必须交给 L4）：
  - 真实物理时序与电气极限（波特率实际偏差、SPI SCLK 最高频率信号完整性、I2C 上升沿与外部上拉阻值）；
  - 引脚电平复用冲突、开漏输出驱动能力、外部模拟电压/ADC 采样精度；
  - 真实高温/电压波动/EMI 干扰下的抗扰度、Flash 物理掉电半写损坏恢复。

---

### L4：真板单板 HIL 与双板物理对测

1. **测什么**
   - **基础连通与启动复位验收**（`vt info`、`vt list`、`vt seq caps`、`vt fault-check`、`vt run arch_spec`）：验证 `buf_size >= 256`、`assert_trap=1`，以及冷复位/WDT 复位后 `vsf_test_persist` 持久化槽单次上报不循环。
   - **片上自环与板载全量 `hal_spec_*`**：跑通本板所有已接线外设（如 SPI MOSI↔MISO 自环、USART TX↔RX 自环、GPIO↔EXTI、ADC↔DAC、Flash 安全扇区擦写读）。
   - **真板参数边界穷举与灰盒模糊**（`vsf_param_fuzzer.py --mode dense --real-hw --auto-caps` 与 `--mode cov`）：在真实芯片上完成 `1..65B` 逐字节和 `2^k±1` 扫描。
   - **双板物理总线对测**：两块开发板直连 `SPI`（SCK/MOSI/MISO/CS）、`USART`（TX↔RX）、`I2C`（SDA/SCL + 外部上拉）以及 `hal.gpio.sync` 同步线，用 `quint_itf_to_vt_seq.py --domain spi_link|i2c_link|usart_link --real-hw` 做双向主从角色互换、短事务/NACK 注入、突发单端硬复位总线不锁死测试（详见 [新板/新芯片移植与分级验收指南](../board_porting_and_verification_guide.md) §3）。
   - **自动化台架编排**（`test/vsf_bench/`）：串联编译、SWD/UF2 烧录、串口测试与退出码判定。
2. **抓什么 Bug**
   - Early-CPL 假完成（从机刚写入硬件 TX FIFO 就上报完成回调，随后被主机时钟拉空导致实际发错字节）；
   - 物理线未排空就误报空闲（如 UART DMA 停止但移位寄存器还在发送停止位）；
   - I2C 上拉过弱导致 400 kHz 超时或仲裁丢失、单端异常复位后 SDA 被从机死拉低锁死；
   - 中断优先级配置不当导致高频收发丢帧或抢占死锁。
3. **不抓什么 Bug**
   - 大规模组合路径下的数学无溢出保证（那是 L2 的职责）；纯物理板卡测试跑一次时间成本高，不适合代替 L0/L1 做高频代码级逻辑回归。

---

## 三、实操清单（Copy-Paste 可直接跑的命令）

以下所有路径与参数均对应当前 VSF 上游仓库真实文件，可在仓库根目录直接执行。

### L0：静态、模板与测试质量检查

```bash
# 1. Clang AST 门禁自身正/负样例自测
python3 test/qa/test_qa.py

# 2. 生成 compile_commands.json 并对改动文件跑 clang-qa（clang-tidy + clang-query）
cmake -S test -B build/qa -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
python3 script/qa/run_qa.py -p build/qa --git-diff origin/master
# 或显式指定新增/修改的驱动文件：
python3 script/qa/run_qa.py -p build/qa source/hal/driver/<vendor>/<series>/<periph>.c

# 3. 校验 test/**/*.c 行数 <=800、函数 <=120、零 0-断言测试用例
python3 test/qa/test_test_quality_gate.py

# 4. 校验 HAL 模板结构与 ARM GCC 模板编译（需要 arm-none-eabi-gcc）
python3 test/hal_test/hal_test.py
python3 script/hal/check/compare_template.py -o build/template_cmp
```

- **通过判据**：全部命令退出码 `0`；`run_qa.py` 输出 `0 failed`；`test_test_quality_gate.py` 输出 `PASS` 且 `violations=0, stale=0`。
- **常见排查**：
  - `hal-mutable-static` 误报在跨实例共享时钟引用计数上 → 在该行加 `// vsf-qa: allow-hal-mutable-static (<具体原因>)`；
  - `non-fifo-hw-wait` 误报在 2 周期硬件时钟同步上 → 加 `// vsf-qa: allow-non-fifo-hw-wait (<具体原因>)`。

### L1：宿主单测、Sanitizer 与公共组件回归

```bash
# 1. 构建并运行全量宿主 C 测试（开启 ASan + UBSan）
cmake -S test -B build/asan -G Ninja \
  -DCMAKE_C_COMPILER=clang \
  -DVSF_HAL_TEST_SANITIZERS=ON
cmake --build build/asan -j
ctest --test-dir build/asan --output-on-failure -LE tsan

# 2. 只跑 HAL 单元测试与 Spec Mock 契约套件（含 param fuzzer 与 ITF 自测）
ctest --test-dir build/asan --output-on-failure -L hal -LE tsan
# 常见核心目标直跑：
./build/asan/unit/hal/test_hal_unit_all --run "*"
./build/asan/module/hal/spec/test_hal_spec_all --run "*"

# 3. 多线程 TSan 竞态检测（Linux / Clang 环境）
cmake -S test -B build/tsan -G Ninja -DCMAKE_C_COMPILER=clang -DVSF_HAL_TEST_TSAN=ON
cmake --build build/tsan --target vsf_tsan_tests -j
ctest --test-dir build/tsan --output-on-failure -L tsan -V

# 4. LLVM 源码覆盖率与 C 源码变异测试（校验断言是否真能杀掉 Bug）
cmake -S test -B build/cov -G Ninja -DCMAKE_C_COMPILER=clang -DVSF_HAL_TEST_COVERAGE=ON -DVSF_TEST_MODULE=hal
cmake --build build/cov --target coverage
cmake --build build/asan --target mutate
```

- **通过判据**：`ctest` 全部 PASS 且 ASan/UBSan/TSan 零报错；`mutate` 目标无未预期存活的关键分支变异。
- **常见排查**：若修改过 `test/spec/registry/hal_test_catalog.yml` 却忘了重新生成测试文件，跑 `python3 test/spec/scripts/gen_hal_tests.py --check` 确认无漂移（需要重新生成时执行 `--all` 或 `--periph <p>`）。

### L2：CBMC 与 Frama-C ACSL 形式化验证

```bash
# 1. 列出并运行 HAL 组全部 CBMC 有界证明（需安装 cbmc 与 arm-none-eabi-gcc）
python3 test/spec/cbmc/run_all.py --list
python3 test/spec/cbmc/run_all.py --group hal -j 4 --timeout 180

# 2. 运行 Frama-C ACSL 卫生检查（纯本机零容器依赖）
python3 test/spec/acsl/run_wp.py --hygiene-only

# 3. 在 Frama-C 34.0 + Why3 + Z3/Alt-Ergo 环境中运行 WP/Eva 证明及负例变异击杀
python3 test/spec/acsl/run_wp.py --list
python3 test/spec/acsl/run_wp.py --filter spi,usart,i2c,rtc --jobs 4
```

- **通过判据**：CBMC 返回 `Summary: N/N passed`；`run_wp.py` 所有 `positive` 单元全部 `valid` 且全部 `mutants` 均显示 `killed`（即注入变异后至少 1 个 goal 失败）。
- **常见排查**：CBMC 若报 `unwinding assertion` 失败，说明 `manifest.json` 里该 harness 的 `unwind` 上限小于代码实际循环次数，不可关闭 `--unwinding-assertions`，应核对真实循环上界并调整 `unwind` 或重写边界。

### L3：Quint 规约检查与 ITF 轨迹重放（宿主 + 真板）

```bash
# 1. 类型检查 .qnt 规约并运行 TLC 模型检验 + 变异体击杀
quint typecheck test/spec/quint/hal/spi/spi_contract.qnt
python3 test/spec/scripts/spec_regress.py test/spec/manifests/hal.yml --repo-root . --only hal_spi_contract,hal_usart_contract,hal_i2c_master_contract,hal_dma_contract

# 2. 宿主 Mock 全量 ITF 轨迹自测（含单机 4 域 + 双机 3 链路，若装有 quint 则实时抽样 3 个种子）
python3 test/spec/scripts/quint_itf_to_vt_seq.py --self-test --bin ./build/asan/module/hal/spec/test_hal_spec_all

# 3. 单纯导出某条 Quint 轨迹对应的 vt seq 序列（用于人工排查或离线比对）
python3 test/spec/scripts/quint_itf_to_vt_seq.py \
  --domain spi --inst spi0 \
  --quint-spec test/spec/quint/hal/spi/spi_contract.qnt \
  --main spi_contract --seeds 3 --real-hw --irq-mask 0 --emit-only

# 4. 驱动真实开发板执行 Quint ITF 轨迹重放（将 <board_bridge> 替换为串口/CDC/SWD 邮箱桥接命令）
python3 test/spec/scripts/quint_itf_to_vt_seq.py \
  --cmd-bridge "<board_bridge>" --real-hw --irq-mask 0 \
  --domain spi --inst spi2 \
  --quint-spec test/spec/quint/hal/spi/spi_contract.qnt \
  --main spi_contract --seeds 5

# 5. 若硬件 DMA 强制 4B 对齐，显式关闭非对齐偏移注入：
python3 test/spec/scripts/quint_itf_to_vt_seq.py \
  --cmd-bridge "<board_bridge>" --real-hw --irq-mask 0 --no-unaligned \
  --domain dma --inst dma1 \
  --quint-spec test/spec/quint/hal/dma/dma_contract.qnt \
  --main dma_contract --seeds 5

# 6. 公共组件（如 mrequest_i2c / SimBus 双端）直接 C 差分 ITF 重放
python3 test/spec/scripts/itf_replay.py \
  --spec test/spec/quint/hal/i2c/mrequest_i2c.qnt \
  --main mrequest_i2c_fixed \
  --replay-bin ./build/asan/spec/diff/hal/vsf_mrequest_i2c_itf_replay \
  --traces 10
```

- **通过判据**：`spec_regress.py` 全部条目实际结果与 `expect` 一致（`pass` 全过、`violation` 全触发）；`quint_itf_to_vt_seq.py` 输出 `PASS: ITF replay succeeded ... (cov_edges=...)` 且 `cov_edges > 0`。
- **常见排查**：
  - 宿主全绿但真板 `WAIT_CB` 超时 → 检查是否遗漏 `--real-hw` 或 `--irq-mask 0`，以及板级 `VSF_SPEC_OP_IRQ_ENABLE` 在 `arg1 == 0` 时是否映射了正确完成中断位；
  - USART `CANCEL` 后 `EXPECT_BUSY(0)` 报 `actual=1` → 确认已加 `--real-hw`（会插入 `CUSTOM:7:20` 等物理移位寄存器排空）；
  - 串口偶发 `ERROR: seq crc mismatch` → 检查串口线质量与 `run_vt_seq_on_cmd` 桥接脚本是否正确返回全部输出行（脚本会自动发 `vt seq abort` 重试最多 2 次）。

### L4：真板单板 HIL 与双板对测

```bash
# 1. 板载控制台基础自检（串口终端内执行）
vt info
vt list
vt seq caps
vt fault-check
vt run arch_spec
vt run hal_spec_spi
vt run hal_spec_flash

# 2. 真板密集参数边界扫射（1..65B 全遍历 + 2^k±1 稀疏至 buf_size-16）与覆盖率引导模糊
python3 test/spec/scripts/vsf_param_fuzzer.py \
  --cmd-bridge "<board_bridge>" --real-hw --auto-caps \
  --mode dense --domain spi --inst spi2

python3 test/spec/scripts/vsf_param_fuzzer.py \
  --cmd-bridge "<board_bridge>" --real-hw --auto-caps \
  --mode cov --domain usart --inst usart3 --iters 100 --seed 42

# 3. 双板物理对联：实时将双机链路 Quint 轨迹拆分为 Master/Slave 两路输出或驱动双端桥接
python3 test/spec/scripts/quint_itf_to_vt_seq.py \
  --domain spi_link --inst spi1 --real-hw --irq-mask 0 \
  --quint-spec test/spec/quint/hal/spi/spi_master_slave_link.qnt \
  --main spi_master_slave_link --seeds 3 --emit-only
```

- **通过判据**：所有单板套件 `fail=0, fault=0`（无意外重启；硬件不支持项为明确原因的 `SKIP`）；`vsf_param_fuzzer.py` 输出 `PASS`；双板对测双向主从互换与突发单端复位后总线恢复全部 PASS。

---

## 四、防误区检查表（上线前逐条打勾）

1. **只测 Happy Path，漏掉非法域与取消恢复**
   - *陷阱*：只验证“配置好参数 → 发 16 字节 → 收到完成回调”，从不测 `NULL` 指针、0 长度、未 `enable` 就发起传输、`BUSY` 重入、传输中途 `cancel()` 后立刻重发新请求，以及不 `fini()` 直接热 `re-init`。
   - *防线*：确保跑通 `hal_spec_<p>` 负向用例与 `quint_itf_to_vt_seq.py` 多步交错轨迹，并开启 `VSF_TEST_CFG_ASSERT_TRAP=ENABLED`。
2. **把 `VSF_HAL_ASSERT` 降级成静默判空，或写 0 断言假绿用例**
   - *陷阱*：为了“不崩溃”把 `VSF_HAL_ASSERT(ptr != NULL)` 改成 `if (ptr == NULL) return;` 且不返回错误码，或者为了赶进度在测试函数里只调一遍初始化不写任何 `EXPECT_*` / `VSF_TEST_ASSERT`。
   - *防线*：调试期保持断言快失败（Release 路径按契约返回 `VSF_ERR_INVALID_PARAMETER`）；所有 `test/**/*.c` 必须过 `test/qa/test_test_quality_gate.py`。
3. **做了“空洞的”CBMC / ACSL 证明，从未做撤回修复负例**
   - *陷阱*：证明脚本显示 `PASS` 就以为万事大吉，实际上可能因为 `unwind` 太小且未开 `--unwinding-assertions`、或者 `requires` 前置条件写矛盾（`false` 推出任何结论），导致证明本身已经“空真（Vacuous）”。
   - *防线*：像 `test/spec/acsl/manifest.json` 那样，**每条形式化证明必须至少配 1 个已知 Bug 变异体（`mutants`）并实测证伪通过（`expect_kill=True`）**；修改完驱动也建议用 `c_mutate.py` 抽检单测杀伤率。
4. **真板 Flash 测试没锁安全扇区，擦爆自身固件或参数区**
   - *陷阱*：直接把片内 Flash 地址 `0x0` 或固定偏移写进测试，结果擦除了正在运行的 `.text`/Bootloader/校准参数，导致板子变砖或后续启动异常。
   - *防线*：板级必须实现 `vsf_board_get_flash_test_region()` 并动态校验安全区起址在 `__vsf_board_flash_lma_end` 之后；同时依赖 `vsf_spec_flash` 的单用例/单会话擦除预算保护，防止死循环磨废 Flash。
5. **测完忘了把真板恢复原固件与清空持久化故障槽**
   - *陷阱*：跑完 SRAM 加载的测试固件、或者故意触发过 WDT / HardFault 复位测试后，板子里仍留着测试固件或 `vsf_test_persist` 故障标志，导致下一位同事或后续业务测试误报异常重启。
   - *防线*：测试收尾时务必执行一次 `vt fault-check` 消费并清零持久化槽，并在脱离占板前将开发板恢复烧录为基线业务固件（纯 SRAM 试点则务必做一次干净冷复位恢复 Flash 启动）。

# 《 VSF test 测试框架架构与规范》

## 1. 概述与设计原则

&emsp;&emsp;`vsf_test` 是 VSF 生态的嵌入式自测与软硬协同测试框架，与宿主机编排器 `vsf-bench` 共同构成覆盖 **新架构 Bringup → 新芯片外设验证 → 协议栈与业务组件回归 → 多板集成互联** 的全生命周期验证基础设施。

&emsp;&emsp;本架构直接面向重构后的上游 `vsf/source/component/test/vsf_test/`，不保留历史兼容性包袱，遵循以下核心设计原则：

1. **L0 第一天即接入 `vsf-bench`**：`vsf-bench` 仅依赖串口输出（以及可选的烧录/复位/SWD 能力），从新架构移植第一天起即可驱动板端并自动采集结构化结果，绝非后期阶段才引入的工具。
2. **最小依赖分层演进**：按被测目标基础设施能力划分为 **L0 → L1 → L2** 三层，核心引擎在 L0 阶段对 VSF Kernel、VSF HAL、`vsf_stream`、`vsf_trace`、`vsf_systimer` 保持 **零强依赖**。
3. **跨编译器无冲突注册**：采用链接段自动收集（GCC/Clang/IAR/MSVC 统一宏）为主、Stage-0 极端裸机显式注册宏为辅，彻底消除中央巨型注册表与多团队合并冲突。
4. **单串口人机与机器协议共存**：采用纯文本行协议 + `@VT` 结构化事件前缀，普通 `printf` / `vsf_trace` 调试日志与机器解析事件在同一物理串口透明共存，零二进制转义负担。
5. **提供机制，不写死策略**：框架与工具链提供正交机制原语并暴露板级代价画像，由 LLM 或调用方依据当前场景自主权衡执行策略（单条直跑、RAM 快测、分片全量回归或 PC 并行）。
6. **三仓职责严格分层**：上游 `vsf` 沉淀引擎与通用套件，`vsf.demo` 维护统一标准测试 App 与 Bringup 模板，业务项目仓只作为 Suite Provider 挂载私域测试。

---

## 2. 总体架构与三仓分层落位

### 2.1 系统分层架构

```mermaid
flowchart TB
    subgraph Host["宿主机编排层 (vsf-bench)"]
        LLM["调用方 / LLM 策略决策<br/>(依据板级代价画像选择加载与筛选策略)"]
        CLI["vsf-bench 编排器<br/>(Broker 串口 / 构建 / 烧录 / RAM 直载 / 分片)"]
        Parser["@VT 事件流解析器 & 跨板同步屏障<br/>(超时裁决 / Fault 恢复 / 联合报告)"]
        Instr["宿主机外设与仪表适配器<br/>(逻辑分析仪 / 示波器 / 程控电源 / USBPcap / FT232H)"]
        LLM --> CLI
        CLI --> Parser
        CLI --> Instr
    end

    subgraph App["vsf.demo 统一测试应用层"]
        StdApp["application/component/vsf-test/<br/>(标准测试 App: 仅装配 port 与平台配置)"]
        Tpl["L0 / L1 / L2 最小 Bringup 模板工程"]
    end

    subgraph Proj["业务项目仓 (Suite Provider)"]
        BizSuites["私域组件 / 业务测试套件<br/>(通过链接段自动注册挂载进标准 App)"]
    end

    subgraph VSF["上游 vsf 仓库"]
        Suites["通用测试套件 (test/vsf_test_suite/)<br/>HAL LV0 契约 / Kernel / Utilities / BTstack"]
        Core["vsf_test 引擎核心 (source/component/test/vsf_test/)<br/>注册段收集 / Shell REPL / @VT 输出 / 恢复状态机"]
        Port["vsf_test_port_t 移植层<br/>I/O / 时钟 / WDT + 复位原因 + 持久槽位 / EDA 适配"]
        Suites --> Core
        Core --> Port
    end

    BizSuites -.->|"链接期段合并"| StdApp
    Suites -.->|"链接期段合并"| StdApp
    StdApp --> Core
    CLI <-->|"单串口纯文本命令行 + @VT 事件流<br/>(可选 SWD/JTAG RAM 直载)"| Port
```

### 2.2 三仓职责边界与例外规则

| 仓库 | 定位与职责 | 包含内容 | 禁止/约束 |
| :--- | :--- | :--- | :--- |
| **上游 `vsf`** | 框架引擎与通用契约资产 | `source/component/test/vsf_test/` 引擎核心；`test/vsf_test_suite/` 下 HAL LV0 全外设契约、Arch/Kernel/Utilities/BTstack 通用套件 | 核心头不得硬编码具体 HAL 外设类型或强制绑定具体芯片驱动 |
| **`vsf.demo`** | 统一测试入口与 Bringup 模板 | `application/component/vsf-test/` 标准测试 App（支持 baremetal/eda/thread/linux profile）；新平台 L0/L1/L2 最小模板工程 | 不包含业务私有协议逻辑 |
| **项目仓**（如 `<project-repo>`） | Suite Provider 挂载点 | 业务组件测试套件、板级 `vsf_test_port_t` 与 `fixture` 实例表、板级引脚与硬件代价画像 | **不再重写零散简陋测试 demo**；私域套件直接挂载进 `vsf.demo` 标准 App |

&emsp;&emsp;**不宜合入同一通用 ELF 的 4 类例外**（保持独立 target，但尽可能复用 `@VT` 协议与 `vsf-bench` 编排能力）：

1. **特殊内存布局与启动链路目标**：需要独立链接脚本、强依赖 ITCM/SRAM 锁定、双核异构固件镜像或 Bootloader 本体。
2. **多进程 `--role` 协同编排目标**：宿主机仿真或多进程独立地址空间下，通过命令行 `--role` 拉起多个独立二进制协同验证的场景。
3. **编译期互斥宏 Preset 变体**：依赖相互冲突的全局编译宏开关（如不同的 ABI、调度器内核模式或静态内存池互斥配置），无法在同一份 ELF 中同时编译共存的变体。
4. **纯 Python / 工具链宿主机测试**：如代码生成测试、驱动模板结构校验（`hal_test.py`）、变异测试（`c_mutate.py`）与宿主机 pytest 套件。

---

## 3. L0 → L1 → L2 渐进式 Bringup 模型

&emsp;&emsp;新平台 Bringup 不以“是否接入 `vsf-bench`”划分阶段，而是按 **被测目标侧基础设施就绪度** 划分为三层；`vsf-bench` 从 L0 第一天即通过串口介入执行与取证。

```mermaid
stateDiagram-v2
    [*] --> L0: 原厂 SDK 裸串口就绪
    L0: L0 新 Arch 移植<br/>最低仅需 write + read_byte<br/>零 Kernel/HAL/stream 依赖<br/>验证: 编译器/ABI/setjmp/中断/systimer/arch
    L1: L1 已知 Arch 新芯片对接<br/>优先接入两类测试基础设施级外设:<br/>① 串口平滑过渡至 vsf_usart<br/>② WDT + 复位原因 + 持久槽位<br/>可选启用 Kernel(EDA) 解锁异步用例
    L2: L2 完整 HAL / 组件 / 协议栈<br/>HAL LV0 全外设契约套件<br/>BTstack L0/L1/L2 / 音频 / 业务组件<br/>单板+仪表 / 多板集成测试

    L0 --> L1: Arch 验证通过, 对接芯片向量与时钟
    L1 --> L2: 基础设施就绪, 启用完整外设与协议栈
```

### 3.1 分层能力与 Bringup 检查清单

| 层级 | 目标场景 | 板端最小依赖 | 必须验证对象 | 基础设施级动作与演进重点 |
| :--- | :--- | :--- | :--- | :--- |
| **L0** | 新 CPU 架构移植 | 原厂 SDK 裸串口实现 `vsf_test_port_t`（最低仅 `write` + `read_byte`） | 编译器 ABI、`setjmp`/`longjmp`、异常/中断现场、基本寄存器、`systimer`、最小 `arch` | 零 VSF Kernel / HAL / `vsf_stream` / `vsf_trace` 依赖；`vsf-bench` 第一天接入并采集 `@VT` 行事件 |
| **L1** | 已知 Arch 对接新芯片 | 芯片中断向量、时钟树、`systimer`；两类基础设施级特殊外设 | 时钟/滴答精度、异常向量分发、WDT 复位可靠性、EDA 调度与抢占 | **① 串口/Debug IO**：从原厂 SDK 包装平滑切换至 `vsf_usart` / `VSF_DEBUG_STREAM`<br>**② 硬件看门狗 + 复位原因 + 持久槽位**：`.noinit` / RTC RAM / 备份寄存器或宿主机辅助持久化，实现死循环/关中断挂死/DMA 卡死后自动复位并上报 `@VT FAULT` 跳过继续；可选启用 VSF Kernel (EDA) |
| **L2** | 全栈开发与回归 | 完整 VSF HAL LV0 驱动、Kernel、协议栈与业务组件 | 全外设契约、BTstack L0/L1/L2、音频流水线、多板空口/有线互联 | 接入 `vsf_test_inst_t` 多实例、板级代价画像、逻辑分析仪/示波器/多板 `vsf-bench` 联合编排 |

---

## 4. 核心 C 接口与契约草案

&emsp;&emsp;核心引擎位于 `vsf/source/component/test/vsf_test/`，通过 **移植端口抽象**、**跨编译器段注册** 与 **可插拔硬件恢复状态机** 实现从 L0 到 L2 的平滑演进。

### 4.1 极简移植层 `vsf_test_port_t`

&emsp;&emsp;为彻底解除现有实现中对 `VSF_DEBUG_STREAM_RX`、`vsf_trace` 与 `vsf_systimer_get` 的硬编码耦合，所有底层平台能力均收口到 `vsf_test_port_t`（板级未覆盖的字段使用默认弱实现或安全退化）：

```c
/*================ 1. 持久恢复槽位（跨越 WDT/异常复位） ================*/
typedef enum vsf_test_reset_reason_t {
    VSF_TEST_RESET_COLD = 0,       /* 冷上电 / 正常启动 */
    VSF_TEST_RESET_WDT,            /* 硬件看门狗超时复位 */
    VSF_TEST_RESET_FAULT,          /* 主动故障复位 (HardFault/Panic) */
    VSF_TEST_RESET_EXTERNAL,       /* 外部复位引脚或调试器复位 */
} vsf_test_reset_reason_t;

typedef struct vsf_test_persist_record_t {
    uint32_t magic;                /* 校验魔数，防冷启动随机内存误判 */
    uint32_t seq;                  /* 递增序号 / 运行轮次标识 */
    uint32_t crc32;                /* 结构体校验和 */
    uint8_t  in_progress;          /* 1 = 用例正在执行中（未正常完成即复位判定为 FAULT） */
    uint8_t  fault_code;           /* 触发原因 / 异常向量号 */
    uint16_t case_idx;             /* 当前执行用例索引 */
    char     suite_name[48];       /* 当前执行套件名 */
    char     detail[64];           /* 异常现场补充信息 (PC/LR/file:line 等) */
} vsf_test_persist_record_t;

/*================ 2. 端口能力描述符 ====================================*/
typedef struct vsf_test_port_t {
    /* [L0 必填] 裸字符收发：不依赖 vsf_stream / vsf_trace */
    int      (*write)(const char *buf, size_t len);
    int      (*read_byte)(uint8_t *ch);   /* 非阻塞：有字节返回 1，无数据返回 0，错误返回 <0 */

    /* [L0 可选] 时间基准：未提供时框架退化为序列计数，不阻断 L0 启动 */
    uint64_t (*uptime_us)(void);
    void     (*delay_ms)(uint32_t ms);

    /* [L1 重点] 看门狗、复位原因与持久槽位 */
    void     (*wdt_init)(uint32_t timeout_ms);
    void     (*wdt_feed)(void);
    vsf_test_reset_reason_t (*reset_reason)(void);
    void     (*reboot)(void);

    /* 持久槽位读写：可对接 .noinit / RTC RAM / Backup Reg / 外部辅助存储 */
    bool     (*persist_load)(vsf_test_persist_record_t *out);
    bool     (*persist_save)(const vsf_test_persist_record_t *rec);
    void     (*persist_clear)(void);

    /* [L1/L2 可选] 硬件夹具准备 hook 与板级代价画像 JSON/KV 描述 */
    void     (*hw_config)(const char *cap_tag, const void *inst, bool init);
    const char *board_profile;     /* 例如: "flash_kb=2048,sram_kb=512,ram_boot=1" */
} vsf_test_port_t;
```

&emsp;&emsp;**L0 极简接入原则**：在 L0 阶段只需填充 `.write` 与 `.read_byte` 两个函数指针即可调用 `vsf_test_run(&port)`，框架内部通过自包含的轻量格式化器（如 `vsnprintf`）直接通过 `port->write` 输出文本行与 `@VT` 事件；当迁移至 L1/L2 且 `VSF_USE_TRACE == ENABLED` 时，只需提供桥接到 `VSF_DEBUG_STREAM_TX`/`RX` 与 `vsf_usart` 的标准端口实现即可平滑切换。

### 4.2 跨编译器用例与套件自动注册（链接段收集 + Stage-0 兜底）

&emsp;&emsp;全面废除 `vsf_test_suites.h` / `vsf_test_suites.c` 中的中央手工数组与海量 `#if VSF_TEST_*_ENABLE` 枚举维护模式，改为在核心头提供跨编译器统一注册宏：

- **自动段收集机制（默认路径）**：将每个 `vsf_test_suite_t` 描述符指针或结构体放入专用只读链接段 `.vsf_test.suite`，并标记防裁剪属性（`VSF_CAL_ROOT` / `__attribute__((used))`）：
  - **GCC / Clang**：`__attribute__((used, section(".vsf_test.suite")))`，链接脚本/默认段边界 `__start_vsf_test_suite` ～ `__stop_vsf_test_suite` 遍历扫描。
  - **IAR**：`_Pragma` / `@ ".vsf_test.suite"` + `__root`，使用框架内置 `VSF_CAL_SECTION_START` / `VSF_CAL_SECTION_END`（`__section_begin` / `__section_end`）扫描。
  - **MSVC**：利用 PE COFF 段字母序拼接特性，在 `.vsf_test$a` 放起始哨兵、`.vsf_test$m` 放所有 Suite 指针、`__declspec(allocate(".vsf_test$m"))` + `#pragma comment(linker, "/INCLUDE:...")` 防优化剔除、`.vsf_test$z` 放结束哨兵。
- **极端裸机 Stage-0 显式兜底宏**：针对尚未配置自定义链接脚本、或不支持标准段边界符号的早期最小裸机/奇异工具链环境，提供 `VSF_TEST_CFG_NO_SECTION_SCAN == ENABLED` 模式与一行显式注册宏 `VSF_TEST_REGISTER_SUITE(suite_symbol)`，在初始化函数内直接注入动态指针表（零代码侵入测试用例本体）。

```c
/* 核心套件描述符：解除对具体 HAL 外设枚举与指针类型的硬编码 */
typedef enum vsf_test_exec_mode_t {
    VSF_TEST_EXEC_SYNC = 0,        /* 同步函数执行（L0 裸机/线程直接调用） */
    VSF_TEST_EXEC_EDA,             /* 异步 EDA 事件驱动执行（L1/L2 协议栈与异步驱动） */
} vsf_test_exec_mode_t;

typedef struct vsf_test_suite_t {
    const char            *name;           /* 唯一套件名，如 "hal.gpio.output_input" */
    const char            *tags;           /* 逗号分隔属性标签，如 "hal,gpio,l2,fast" */
    const char            *cap_req;        /* 所需实例能力标签，如 "hal.gpio"；NULL 表示无外设依赖 */
    vsf_test_exec_mode_t   exec_mode;
    uint16_t               case_count;
    uint16_t               params_stride;
    uint32_t               timeout_ms;     /* 建议单用例看门狗超时（0 表示使用全局默认） */
    const void            *params_table;   /* 可选静态参数表首地址 */
    void (*run_fn)(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);
    uint8_t                needs_ready;    /* 是否在开始前输出 :READY 同步点 */
} vsf_test_suite_t;

/* 统一声明与段自动注册宏（GCC/Clang/IAR/MSVC 透明适配） */
#define VSF_TEST_SUITE_REGISTER(_sym) \
    VSF_CAL_ROOT VSF_CAL_SECTION(".vsf_test.suite") \
    static const vsf_test_suite_t * const __vt_reg_##_sym = &(_sym)

/* 极端裸机 Stage-0 显式注册兜底（关闭段扫描时生效） */
#define VSF_TEST_REGISTER_SUITE(_sym) \
    vsf_test_register_suite(&(_sym))
```

&emsp;&emsp;**实例解耦**：现行 `vsf_test_inst_t` 不再在 `vsf_test.h` 中前向声明 `vsf_i2c_t` 等 12+ 种 HAL 类型，改为 `(cap_tag, name, void *handle)` 三元组，套件通过 `cap_req` 字符串（如 `"hal.usart"`、`"btstack.hci"`）与板级注册的实例池动态匹配。

### 4.3 异步用例执行支持

&emsp;&emsp;现行 `vsf_test_run_suite_case` 仅在单次 `setjmp` 同步调用栈内运行 `jmp_fn`，导致 `arch_preempt` 等异步用例不得不在主线程轮询 `VSF_TEST_WAIT_FOR`（参见 `arch_preempt.c`）。新契约增加 `vsf_test_ctx_t` 异步完成原语：

- 当 `exec_mode == VSF_TEST_EXEC_SYNC` 时，引擎以 `setjmp`/`longjmp` 包裹 `run_fn`，函数返回或断言跳出即完成用例。
- 当 `exec_mode == VSF_TEST_EXEC_EDA`（需启用 VSF Kernel）时，引擎在专职 Test Runner EDA 中调度用例，`run_fn` 发起异步操作后可立刻返回，由回调或异步状态机在结束时调用 `vsf_test_finish(ctx, VSF_TEST_RESULT_PASS/FAIL/SKIP)` 通知引擎推进下一条用例；超时同样受看门狗与 EDA 定时器双重守卫。

### 4.4 WDT + 持久槽位防挂死恢复状态机

```mermaid
flowchart TD
    Boot["芯片上电 / 复位启动"] --> Load["调用 port.persist_load(&rec)"]
    Load --> Check{"Magic/CRC 有效且<br/>rec.in_progress == 1 ?"}
    Check -- "否 (冷启动/正常进入)" --> Idle["输出 @VT READY<br/>进入交互 Shell / 等待命令"]
    Check -- "是 (上次用例执行中途复位)" --> Reason["读取 port.reset_reason()"]
    Reason --> EmitFault["自动上报结构化故障事件:<br/>@VT FAULT suite=... case=... reason=... detail=..."]
    EmitFault --> Clear["清除 rec.in_progress<br/>记录该用例为 FAULT 并跳过"]
    Clear --> ResumeCheck{"当前处于批跑队列?<br/>(如 run-all / 续跑模式)"}
    ResumeCheck -- "是" --> NextCase["从 rec.case_idx + 1 继续执行后续用例"]
    ResumeCheck -- "否" --> Idle

    RunCase["执行单个用例"] --> Save["写入持久槽位:<br/>in_progress=1, suite, case_idx<br/>port.persist_save()"]
    Save --> Feed["调用 port.wdt_feed()"]
    Feed --> Exec["调用 suite.run_fn()"]
    Exec -- "正常结束 / 断言跳转" --> SaveDone["清除 in_progress=0<br/>上报 @VT PASS / FAIL / SKIP"]
    Exec -- "死循环 / 关中断 / HardFault" --> Reset["WDT 超时或异常触发 port.reboot()"]
    Reset -.->|"硬件复位"| Boot
```

&emsp;&emsp;**双重持久保证**：若 L1 初期芯片内部 `.noinit` / RTC RAM / 备份寄存器尚未启用，也可由 `vsf-bench` 宿主机在串口侧记录正在执行中的 `@VT START` 游标；一旦检测到看门狗/异常复位后重新吐出 `@VT READY`，`vsf-bench` 同样可独立判定上一条在途用例为 `FAULT` 并向设备下发跳过续跑指令。

---

## 5. 单串口交互与 `@VT` 结构化协议规范

### 5.1 协议共存原则

&emsp;&emsp;物理调试串口同时服务于 **人工交互调试**、**业务/内核普通日志 (`printf` / `vsf_trace`)** 与 **`vsf-bench` 自动化解析**。约定如下：

1. **纯文本行协议**：每条机器事件独占一行（以 `\n` 或 `\r\n` 结尾），无二进制帧头与转义字节。
2. **明确行前缀**：所有机器可解析结构化事件均以 **`@VT `**（注意 `@VT` 后跟单个空格）开头；不以 `@VT ` 开头的任意输出均视为普通人机日志或 Shell 回显，解析器直接透传归档而不误触发状态机。
3. **L0 零依赖就绪**：所有 `@VT` 行由引擎核心直接经 `port.write` 输出，不依赖 `vsf_trace` 格式化前缀（消除现有 `vsf_test.c` 强制拼接 `[vsf-test] [t.us]` 时间戳才能匹配正则的脆弱耦合）。

### 5.2 交互式 Shell 命令集

&emsp;&emsp;Shell REPL 提供人类可读且可脚本化的统一 `vt` 短命令（支持行编辑与空格分词）：

| 命令 | 说明 | 示例 |
| :--- | :--- | :--- |
| `vt info` | 输出板级代价画像、运行环境（Arch/Kernel/Port 能力）与内存占用 | `vt info` |
| `vt list [filter]` | 列出当前固件驻留的套件与标签，支持名称/Tag 通配过滤 | `vt list tag:hal` / `vt list gpio*` |
| `vt cases <suite>` | 列出指定套件的用例数量及描述 | `vt cases hal.gpio.output_input` |
| `vt run <filter> [kv]` | 零重烧直跑匹配的套件或单条用例（支持 `suite`、`suite#idx`、`*`、`tag:xxx`） | `vt run hal.usart.baud#2 baudrate=921600` |
| `vt config <suite> <kv>` | 设置套件级默认 KV 参数 | `vt config hal.usart.tx mode=8n1` |
| `vt fault-check` | 查询并导出最近一次持久槽位记录的故障现场 | `vt fault-check` |
| `vt trace <level>` | 设置日志等级（`none/error/warn/info/debug`） | `vt trace warn` |

### 5.3 `@VT` 结构化事件语法

&emsp;&emsp;通用格式为：`@VT <TYPE> [key=value ...]`（含空格的字符串值使用双引号 `"..."` 包裹并转义 `\"`）。

| 事件类型 | 触发时机 | 关键字段 | 示例 |
| :--- | :--- | :--- | :--- |
| `@VT READY` | 系统启动完成 / Shell 就绪 | `abi=1`, `suites=<N>`, `reset=<reason>` | `@VT READY abi=1 suites=42 reset=cold` |
| `@VT INFO` | 响应 `vt info` 或汇报板级画像 | `arch`, `kernel`, `flash_kb`, `sram_kb`, `ram_boot`, `wdt` | `@VT INFO arch=cortex-m4 kernel=eda flash_kb=1024 sram_kb=256 ram_boot=1 wdt=1` |
| `@VT SUITE` | 响应 `vt list` 逐条枚举 | `idx`, `name`, `cases`, `tags`, `cap` | `@VT SUITE idx=0 name=hal.gpio.output_input cases=2 tags=hal,gpio,fast cap=hal.gpio` |
| `@VT START` | 单个用例开始执行前 | `suite`, `case`, `inst`, `ts_us` | `@VT START suite=hal.gpio.output_input case=0 inst=gpio0 ts_us=120400` |
| `@VT READY_IO` | 当 `needs_ready=1` 且外设已配置完毕等待宿主机激励 | `suite`, `case` | `@VT READY_IO suite=hal.usart.rx_data case=0` |
| `@VT STEP` | 用例内部关键步骤里程碑（多板同步/阶段诊断） | `suite`, `case`, `name`, `state` | `@VT STEP suite=bt.l2.conn case=0 name=adv_started state=ok` |
| `@VT METRIC` | 上报定量性能/精度指标 | `suite`, `case`, `key`, `val`, `unit` | `@VT METRIC suite=hal.gpio.toggle_freq case=0 key=freq val=4200000 unit=Hz` |
| `@VT ASSERT_FAIL` | `VSF_TEST_ASSERT` 触发断言失败 | `suite`, `case`, `file`, `line`, `func`, `expr` | `@VT ASSERT_FAIL suite=hal.gpio.output_input case=0 file=gpio.c line=127 func=run expr="rd==in"` |
| `@VT FAULT` | WDT 超时或异常复位重启后自动上报 | `suite`, `case`, `reason`, `detail` | `@VT FAULT suite=hal.dma.sg case=1 reason=wdt detail="irq_locked"` |
| `@VT PASS` / `FAIL` / `SKIP` | 单个用例执行结束判定 | `suite`, `case`, `dur_us`, `reason` | `@VT PASS suite=hal.gpio.output_input case=0 dur_us=3420` |
| `@VT DONE` | 本次 `vt run` 批次结束汇总 | `total`, `pass`, `fail`, `skip`, `fault`, `dur_ms` | `@VT DONE total=12 pass=11 fail=0 skip=0 fault=1 dur_ms=4820` |

### 5.4 与逻辑分析仪离线 Marker 的关系

&emsp;&emsp;对于需要示波器/逻辑分析仪解码波形窗口的硬件用例（对应 `tools/vsf_bench/vsf_test/marker.py` 与 `VSF_TEST_CFG_EMIT_MARKERS`），`@VT START`、`@VT READY_IO` 与 `@VT PASS/FAIL/SKIP` 天然承担线缆时间窗口边界信号的角色（`ts_us` 与串口电平边沿对应），无需另造第二套平行命名格式；在 `VSF_TEST_CFG_EMIT_MARKERS` 启用时，框架仅在发射上述三类 `@VT` 边界行后追加 `VSF_TEST_MARKER_DELAY_MS` 稳定延时，即可保证逻辑分析仪在测试波形起振前完成帧边界捕获。

### 5.5 PC/Host 统一 CLI 入口（`vsf_test_cli_run`）

&emsp;&emsp;在 PC/Host 与 Linux/Standalone 目标上，不再在 `vsf.demo` 测试应用和各下游项目仓重复维护 `argc`/`argv` 解析胶水。上游 `vsf/source/component/test/vsf_test/vsf_test_shell.{h,c}` 统一提供：

```c
extern int vsf_test_cli_run(vsf_test_t *engine, int argc, char **argv);
```

- **三边共用**：上游通用套件宿主构建、`vsf.demo/application/component/vsf-test/main.c`（PC/Host 入口）与下游业务仓 `tests/host/` 均直接调用 `vsf_test_cli_run(...)`；当 `engine == NULL` 且尚未初始化时，自动解析全局默认引擎并绑定 `vsf_test_port_stdio` 完成初始化。
- **全量参数语义**：
  - 无参数（`argc <= 1`）：输出 `@VT READY`，执行 `vsf_test_fault_check` 并默认运行全部已注册套件（`*`）；无注册用例或任一用例 `FAIL`/`FAULT` 返回 `1`，全部 `PASS`/`SKIP` 返回 `0`。
  - `--info` / `--list [filter]` / `--cases [filter]`：输出 `@VT READY` 后转发对应 `vt` 查询，支持 `*`、通配符、`tag:<t>`、`!tag:<t>` 及逗号分隔多 filter。
  - `--run [filter] [k=v ...]`：支持单 filter、`suite#idx`、逗号分隔多 filter 与位置/显式 KV 参数注入；缺省 filter 时回落为 `*`。
  - `--role <r>` / `--trace <level>` / `--fault-check`：注入 `role=<r>` 参数、设置引擎日志等级或先执行持久槽位故障检查，并可与 `--run` / `--list` / `--shell` 组合。
  - `--shell`：进入交互式 `vt` Shell REPL（`vsf_test_start`）。
  - `--help` / `-h`：打印用法并返回 `0`；非法参数或缺少参数值返回 `2`。

---

## 6. 正交构建与执行机制原语（机制与策略分离）

&emsp;&emsp;框架与 `vsf-bench` 严格遵循 **“提供机制，由 LLM/调用方按场景选择策略”**，绝不在工具或固件中写死分片大小或强制烧录方式。

### 6.1 四项正交机制原语

1. **运行时零重烧筛选直跑（`vt list` + `vt run <filter>`）**：
   - 目标板若已驻留对应测试固件，宿主机通过 `vt list` 核对驻留清单后直接下发 `vt run` 执行指定套件、单条用例或 Tag 子集，跳过编译与烧录环节（秒级反馈）。
2. **编译期任意粒度筛选（`VSF_TEST_SELECT` / Tag 表达式）**：
   - CMake / 构建系统暴露标准筛选参数 `-DVSF_TEST_SELECT="<expr>"`（如 `tag:l0`、`suite:hal.gpio.*`、`!tag:slow`），在编译/链接期精确裁剪进入目标 ELF 的套件集合，适配极小 Flash（如 32KB–128KB MCU）或极速增量编译场景。
3. **多加载介质支持（Flash 烧录 vs RAM-only 直载执行）**：
   - 除常规 Flash 编程（SWD/DFU/esptool/UF2）外，当目标芯片具备 SWD/JTAG 接口且可用 SRAM 充足时，构建系统支持输出 RAM 链接变体镜像，`vsf-bench` 通过调试器直接将镜像加载至 SRAM 并设置 PC/SP 运行（免除 Flash 擦写损耗与等待时间，实现 1–3 秒级改码闭环）。
4. **`vsf-bench` 分片批跑与汇总编排**：
   - 当全量测试集超出单颗芯片 Flash 容量或单次运行超时预算时，`vsf-bench` 接收分片清单或按构建预设自动切分为多个分片 Build，依次完成“编译 → 加载 → 跑测 → 采集 `@VT` 事件”，并自动聚合为单份全量测试报告。

### 6.2 板级代价画像与策略选择矩阵

&emsp;&emsp;每块开发板通过板级配置与运行时 `vt info` 共同暴露 **板级代价画像**：

```yaml
# 板级代价画像示例（供 LLM / 调度器在决策前查询）
board_profile:
  flash_kb: 2048
  sram_kb: 264
  supports_ram_boot: true
  typical_build_s: 6.5
  typical_flash_s: 12.0
  typical_ram_load_s: 1.5
  resident_suites_query: "vt list"
```

&emsp;&emsp;调用方 / LLM 根据当前任务目标与代价画像自主决策：

| 场景特征 | 推荐策略组合 | 典型代价 |
| :--- | :--- | :--- |
| 调试单个外设驱动 Bug（且该用例已在板端） | `vt list` 确认驻留 → `vt run <suite>#<case>` 零重烧直跑 | < 1 s |
| 频繁改 C 代码且目标支持 SWD + 足够 SRAM | `VSF_TEST_SELECT` 选中目标套件 + **RAM-only 直载** | ~2–5 s/轮 |
| 目标 Flash 充裕但无 RAM 直载（如 ESP32/USB DFU） | 全集或单模块 Flash 烧录 + 后续多轮 `vt run` 复测 | 首次 ~15 s，后续 < 1 s |
| 小 Flash MCU（如 64KB）做全量 HAL 回归 | `VSF_TEST_SELECT` 分片构建 + `vsf-bench` 分片批跑汇总 | 全自动分段无人工干预 |
| 纯算法 / 框架逻辑 / Host 模拟驱动 | PC Host 原生编译 + `ctest` 多核并行（不占物理板锁） | < 2 s |

---

## 7. Unit / Component / 多板 Integration 编排架构

&emsp;&emsp;基于 `vsf_test` + `vsf-bench` 统一支撑三类测试形态，**板端与宿主机边界清晰**：板端只负责轻量执行本地动作、接收 `role`/KV 参数与吐 `@VT` 事件；跨板同步屏障、超时裁决、Fault 恢复与联合报告完全由 `vsf-bench` 编排器负责。

### 7.1 三类测试形态对比

| 测试形态 | 参与实体 | 典型用例 | 同步与判据主体 |
| :--- | :--- | :--- | :--- |
| **单板 Unit** | 1 块 DUT（或 PC Host） | Arch/Kernel/CRC/状态机/无外设自检 | 板端自断言（`@VT PASS/FAIL`） |
| **单板 Component** | 1 块 DUT + 宿主机外设/仪表（LA、示波器、PPS 电源、FT232H、USBPcap） | USART 波特率精度、GPIO 翻转频率、USB 枚举与音频流波形、低功耗电流测试 | 板端吐 `@VT READY_IO` / `STEP`；`vsf-bench` 驱动仪表激励并联合判据 |
| **多板 Integration** | 2～4 块 DUT（如多块 ESP32 空口 BTstack L2 对测；AT32F435 ↔ ESP32 双 MCU 互联） | BLE 广播/扫描/建连/GATT 吞吐、主从 SPI/UART 跨芯片协同协议 | `vsf-bench` 并发持有各自串口 Broker，通过 `role` 注入、步进屏障与超时仲裁输出联合报告 |

### 7.2 多板 Integration 编排时序图

```mermaid
sequenceDiagram
    autonumber
    participant Bench as vsf-bench 编排器
    participant DUT_A as 板 A (如 ESP32 Central / AT32F435)
    participant DUT_B as 板 B (如 ESP32 Peripheral / ESP32)

    Note over Bench,DUT_B: 1. 初始化与角色注入
    Bench->>DUT_A: vt run bt.l2.gatt role=central,peer_mac=...
    Bench->>DUT_B: vt run bt.l2.gatt role=peripheral
    DUT_A-->>Bench: @VT START suite=bt.l2.gatt case=0
    DUT_B-->>Bench: @VT START suite=bt.l2.gatt case=0

    Note over Bench,DUT_B: 2. 跨板同步屏障 (由 vsf-bench 仲裁)
    DUT_B-->>Bench: @VT STEP suite=bt.l2.gatt case=0 name=adv_ready state=ok
    Bench->>DUT_A: 解除屏障 / 下发触发 (或转发对端参数)
    DUT_A-->>Bench: @VT STEP suite=bt.l2.gatt case=0 name=connected state=ok
    DUT_A-->>Bench: @VT METRIC suite=bt.l2.gatt case=0 key=throughput val=84.2 unit=kbps

    Note over Bench,DUT_B: 3. 结束汇总与 Fault 恢复
    DUT_A-->>Bench: @VT PASS suite=bt.l2.gatt case=0 dur_us=2450000
    DUT_B-->>Bench: @VT PASS suite=bt.l2.gatt case=0 dur_us=2410000
    Note over Bench: 若任一板超时或触发 @VT FAULT,<br/>Bench 立即中止对端并复位双板, 记录联合失败报告
```

---

## 8. 测试生态 5 大有机结合与防冲突契约

&emsp;&emsp;随着单元测试、形式化规约反例、差分对照、多板/负向集成与 Sanitizer 宿主构建逐步合流到同一套 `vsf_test` 基础设施，必须遵守以下 5 项防冲突契约，避免真源分裂、协议污染或未定义行为：

1. **`vsf/test/` 唯一通用套件真源 vs `vsf.demo` 唯一真机 App 壳**：
   - HAL LV0、Arch、Kernel、Utilities 与 BTstack 等通用契约套件唯一沉淀于上游 `vsf/test/vsf_test_suite/`；真机/仿真统一入口固件壳唯一由 `vsf.demo/application/component/vsf-test/` 维护；下游业务项目仓只作为 Suite Provider 挂载私域套件、板级 `vsf_test_port_t` 与 `vsf_test_inst_t` 实例池。严禁在项目仓或子工程复制引擎代码或平行测试 App 壳。
2. **Quint / CBMC / Z3 规约反例沉淀与交互式 Oracle `--replay-fit` stdout 旁路**：
   - Quint 状态机模型检查、CBMC 有界验证与 Z3 约束求解器产出的反例轨迹，应固化为静态参数表或 Golden 向量沉淀为 `vsf_test` 回归用例进入常态化 `ctest` / 板级测试；对于需要由外部 Python 脚本或交互式 Oracle 直接解析原始数值流/拟合曲线的专用命令行模式（如 `--replay-fit`），必须通过显式 CLI 子命令/开关旁路 stdout，避免在常规 `@VT` 事件流中混入无前缀原始数据而破坏 `vsf-bench` 解析器。
3. **差分测试的聚合模式 vs `STANDALONE_ONLY` / Preset 变体分流**：
   - 编译宏彼此兼容的宿主测试默认同时编入单 suite 独立可执行文件与统一聚合可执行文件（如 `vsf_test_host_all`，经 `--run <suite>` 按套件过滤执行）；凡依赖全局互斥编译开关（如不同 ABI/算法档 Preset 变体）、自定义链接布局、负向进程级崩溃探测或独立多进程 `main()` 接缝的目标，一律通过 `STANDALONE_ONLY` 分流为独立 target，严禁强行并入聚合二进制引发 ODR 冲突或宏污染。
4. **单板自测 vs 多板/负向集成的 `tags` + 参数缺失即 `SKIP` 双保险**：
   - 多板空口/有线互联、外置仪表联动及看门狗挂死等负向破坏性用例，必须同时采取两层防误触保护：① 在 `suite.tags` 中显式标注边界标签（如 `integ`、`multi_board`、`negative`、`wdt_negative`），支持编译期 `VSF_TEST_SELECT` 与运行期 `!tag:` 精确剔除；② 在用例入口通过 `vsf_test_param_get(...)` 校验必需的协同/武装参数（如 `peer_mac`、`armed=1`），参数缺失即调用 `VSF_TEST_SKIP(...)` 安全退出，确保无参默认全跑时绝不会误阻塞或触发芯片复位。
5. **`VSF_TEST_SUITE_REGISTER` 段指针 + `no_sanitize("address")` 防 ASan 红区踩段**：
   - 跨编译器段自动注册仅把 `const vsf_test_suite_t * const` 指针放入专用只读段（`.vsf_test$m` 或 `vsf_test_suite`），同时在 `VSF_TEST_SUITE_REGISTER` 注册指针及引擎首尾段哨兵上统一施加跨编译器 `__VSF_TEST_NO_ASAN` 修饰（Clang/GCC ASan 为 `__attribute__((no_sanitize("address")))`，MSVC 为 `__declspec(no_sanitize_address)`），禁止 ASan 在连续指针段中插入全局红区填充（redzone），防止段扫描遍历读入越界红区字节而误报或踩空指针。

---

## 9. 现存代码差异与重构衔接点

&emsp;&emsp;对照当前仓库实测代码，梳理出后续工程实施时的核心差异与迁移衔接点：

| 模块与现存坐标 | 当前代码现状 | 重构目标与衔接动作 |
| :--- | :--- | :--- |
| `vsf/source/component/test/vsf_test/vsf_test.c` (L27-59) | 强依赖 `VSF_USE_TRACE == ENABLED` 及 `vsf_systimer_get()`，无 `port` 抽象；L0 无法脱离 `vsf_trace`/`systimer` 运行 | 引入 `vsf_test_port_t` 字符输出与可选时钟接口；无 `vsf_trace` 时直接走轻量文本行输出 |
| `vsf/source/component/test/vsf_test/vsf_test_shell.c` (L19, L34, L288-354) | 硬编码依赖 `VSF_DEBUG_STREAM_RX` 与 `vsf_stream_read`；命令前缀为 `vsf-test ...`，输出混杂非标准化自由文本 | 改为通过 `port.read_byte` 轮询/中断读取；命令统一演进为 `vt` 前缀并全面输出 `@VT` 结构化行 |
| `vsf/source/component/test/vsf_test/vsf_test.h` (L153-170, L341-453) | 注释中仍留有与 `vsf_test_shell.c` 不一致的旧命令示例（`vsf-test suite --list`）；核心头文件硬编码 `vsf_peripheral_type_t` 与 12+ HAL 前向声明 | 清理过时注释；移除核心对具体 HAL 类型的耦合，改为 `cap_req` 字符串与 `void *` 句柄绑定 |
| `vsf/source/component/test/vsf_test/vsf_test.c` (L102-173, L233-237) | 仅有 `wdt.init/feed` 与 `reboot`，缺少复位原因检查与持久化恢复槽位；异常复位后上下文丢失，无法自动跳过挂死用例 | 落地 `vsf_test_persist_record_t` 状态机与 `reset_reason()` 判读，重启自动发射 `@VT FAULT` 并续跑 |
| `vsf/test/vsf_test_suite/vsf_test_suites.h` & `.c` (L12-205) | 60+ 套件全部手写在同一全局数组中并堆叠 `#if VSF_TEST_*_ENABLE`；与 `vsf_test_suite_data_t` 强绑定 | 改为跨编译器 `.vsf_test.suite` 链接段自动收集 + `VSF_TEST_REGISTER_SUITE` 显式兜底；`CMakeLists.txt` 支持 `VSF_TEST_SELECT` 过滤 |
| `vsf/source/component/test/vsf_test/README.md` | 仍描述早已被废弃的 `testcase_index` / `external_watch_init` / `vsf_test_assist.py` 旧协议 | 已同步更新并指向本正式架构文档 |
| `vsf.demo/application/component/vsf-test/` (`main.c`, `vsf_usr_cfg.h`) | 已经建立了 `BAREMETAL`/`EDA`/`THREAD`/`LINUX` 统一入口雏形，但 `.wdt` 传 `NULL` 且缺少 L0 裸机与板级图像声明 | 作为标准测试 App 基座保留并完善：接入 `vsf_test_port_t`、开启 WDT/持久槽位、自动接收段注册的下游 Suite |
| `tools/vsf_bench/vsf_test/` (`shell.py`, `runner.py`, `suite.py`) | `shell.py`/`runner.py` 依赖正则匹配 `[vsf-test]` 与 `Pass:/pass:` 摘要，`runner.py` 存在 `timeout=10.0` 硬编码且无多板屏障与 Fault 续跑 | 升级解析器原生消费 `@VT` 事件流，支持 `vt info` 代价画像读取、RAM 直载控制、Fault 自动续跑与多板协同状态机 |

---

## 10. 规约驱动的三层全外设 HAL 测试框架

&emsp;&emsp;围绕 18 个 VSF HAL 外设（`adc, dac, dma, eth, exti, flash, gpio, i2c, i2s, pm, pwm, rng, rtc, sdio, spi, timer, usart, wdt`），建立离线生成、表驱动、三层解耦的测试架构（详见 `test/spec/README.md`）：

- **共享声明式微引擎**（`source/component/test/vsf_test/vsf_spec_runner.{h,c}`）：提供 `vsf_spec_op_t` 原语与 `VSF_SPEC_STEP_*` 宏，每条契约用例仅 6–12 行纯数据表，通过 `vsf_spec_find_inst()` 绑定板级注册实例（缺失则 `VSF_TEST_SKIP`）。
- **三层覆盖**：
  1. **Unit**（`test/unit/hal/test_hal_unit_<p>.c`）：实例化 `<p>_template.inc`，校验默认能力与结构体大小（目标 `test_hal_unit_all`）。
  2. **Module Spec**（`test/module/hal/spec/vsf_test_hal_spec_<p>.{h,c}`）：可移植契约套件（生命周期、能力一致性、IRQ 屏蔽隔离、同步取消防陈旧回调），PC 侧由 `test/module/hal/spec/mock/hal_spec_mock_driver.{h,c}` 驱动（目标 `test_hal_spec_all`）。
  3. **Integration**（`test/integration/hal/vsf_test_hal_integ_<scenario>.c`）：15 个跨外设/双实例集成场景覆盖全部 18 个外设（目标 `test_hal_integ_all`）。
- **离线目录与生成器**（`test/spec/manifests/hal_test_catalog.yml` + `test/spec/scripts/gen_hal_tests.py`）：支持 `--all`、`--periph`、`--tier`、`--profile`、`--board`（参见 `test/spec/manifests/profiles/`）、`--itf`（Quint ITF 轨迹转静态步骤表）以及 `--check` 门禁漂移校验。


# VSF Test 组件

&emsp;&emsp;`vsf_test` 是 VSF 嵌入式测试框架的核心组件，负责在目标板上提供零重烧交互式测试 Shell、跨编译器套件自动注册、看门狗/异常复位故障恢复以及单串口 `@VT` 结构化事件协议输出，并与宿主机编排器 `vsf-bench` 协同完成从 L0 新架构移植到 L2 多板集成测试的全流程验证。

## 文档入口

- **完整架构与协议规范**：请查阅 [VSF test 测试框架架构与规范](../../../../document/component/test/README_zh.md)
  - 三仓分层落位（`vsf` / `vsf.demo` / 业务项目仓）与 4 类例外边界
  - L0 → L1 → L2 渐进式 Bringup 模型（`vsf_test_port_t` 最小依赖、WDT + 持久槽位防挂死恢复）
  - 跨编译器链接段自动注册与 Stage-0 显式注册兜底
  - 单串口 `@VT` 结构化事件协议与 `vt` 交互命令集
  - 四项正交机制原语与板级代价画像
  - 单板 Unit / Component 与多板 Integration 编排时序

## 目录结构

```text
source/component/test/vsf_test/
├── CMakeLists.txt
├── README.md
├── vsf_spec_internal.h     # Spec runner 内部共用声明
├── vsf_spec_runner.c       # HAL/Arch/Kernel/Service 声明式测试步进执行器
├── vsf_spec_runner.h       # Spec runner 操作码、状态机与调度接口
├── vsf_spec_seq.c          # vt seq 协议解析、CRC16 校验与动态序列执行
├── vsf_spec_seq.h          # vt seq 动态序列加载器接口
├── vsf_spec_validate.c     # Spec 步骤校验、符号长度解析与等待预算检查
├── vsf_test.c              # 引擎执行器、故障恢复状态机与过滤调度
├── vsf_test.h              # 核心引擎 API、断言宏与链接段注册宏定义
├── vsf_test_cfg.h          # 编译配置项、独立编译兼容与默认值定义
├── vsf_test_cli.c          # PC Host / RTOS 命令行参数入口实现
├── vsf_test_internal.h     # 组件内部模块共用声明
├── vsf_test_perf.c         # 硬件周期计数器与性能统计指标实现
├── vsf_test_perf.h         # 周期计数、分位统计与性能指标发射接口
├── vsf_test_persist.c      # WDT / 异常复位持久化槽位状态管理
├── vsf_test_port.h         # L0/L1 极简端口抽象与持久化记录定义
├── vsf_test_port_stdio.c   # PC Host / stdio 默认端口实现
├── vsf_test_proto.c        # @VT 协议事件发射、KV 解析与断言失败格式化
├── vsf_test_shell.c        # vt 交互命令解析与分发
└── vsf_test_shell.h        # 单串口行交互 Shell 接口
```

# VSF HAL Template

这份文档主要介绍 HAL 模板的设计思路和目前已知缺陷

## 文件介绍

`vsf_template.h` 是对外的头文件入口，由上层头文件 `hal/driver/common/common.h` 包含
`vsf_template_instance_declaration.h` 为具体外设生成实例的声明，用户通常不需要直接使用
`vsf_template_instance_implementation.h` 为具体外设生成实例的声明，用户通常不需要直接使用
`vsf_template_xxx.h` 主要是xxx外设的枚举/结构体定义和函数声明, 以及一些辅助宏。

## 已知问题

### 外设定义的枚举类型扩展困难

如果给某个外设的枚举添加新的定义，那么会影响所有现存的驱动。
例如 `vsf_adc_mode_t` 添加一个新的模式 `VSF_ADC_REF_VDD_1_5`，那么现有的所有 ADC 驱动都需要添加这个模式的处理。
目前的 workaround 办法仅仅给某个外设的驱动添加。

## 驱动实现后验证清单

基于上述模板完成新外设驱动后，按需执行以下分层验证（完整决策表与模板见 [外设驱动测试选型与 L0–L4 指南](../../../../document/hal/peripheral-driver-testing-guide.md)）：

- [ ] **L0 / L1 模板对齐与宿主回归**：跑 `python3 script/hal/check/compare_template.py`、`python3 script/qa/run_qa.py` 与宿主 `test_hal_unit_all` / `test_hal_spec_all`（开启 ASan + UBSan）。
- [ ] **L2 `fake_reg` CBMC / Frama-C WP（含负例校验）**：
  - 芯片寄存器 LV0 驱动：硬件时序与物理 IRQ 交给 L3/L4；**偏移/对齐/越界/分频/换算/状态机**用 `static <reg_type> fake_reg = {0};` 替换物理 MMIO 基址指针，即可配 `__CPROVER_nondet_*` 与 `__CPROVER_assert` 跑 CBMC（`test/spec/cbmc/run_all.py`）或 Frama-C WP（`test/spec/acsl/run_wp.py`）。
  - 通用 HAL 适配层：stub 底层 HAL 为 `__CPROVER_nondet_*` 并登记 `test/spec/cbmc/manifest.json` 后运行 `run_all.py`。
  - 撤回修复负例：临时撤回一条核心保护后重跑，确认 `VERIFICATION FAILED`（或 WP mutant `killed`），避免空真通过。
- [ ] **L3 Quint ITF 轨迹重放**：用 `python3 test/spec/scripts/quint_itf_to_vt_seq.py` 将 `test/spec/quint/hal/<periph>/*.qnt` 轨迹具象化为边界长度（`1..65`）、非对齐偏移 `{0..3}` 与 `0xC3` Guard Canary，先在宿主 `--bin` 回放，再以 `--cmd-bridge ... --real-hw --irq-mask 0` 在真板跑通且确认 `cov_edges > 0`。



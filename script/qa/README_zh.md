# VSF 通用多域 Clang AST 质量门禁（QA Gate）

[English (README.md)](README.md)

基于 **Clang 真实前端**（`clang-tidy` + `clang-query` + `compile_commands.json`）的**宏展开后**静态质量门禁，按可扩展的**规则域（Domain）**在 [`.clang-qa.json`](../../.clang-qa.json) 中统一注册，彻底摆脱正则与关键字匹配对 VSF 大量宏的误判和漏报。

## 1. 快速上手（3 条命令）

```bash
# 1. 运行门禁自测（校验路径路由 + 各域正/负 AST 用例）
python3 test/qa/test_qa.py

# 2. 在 CMake 工程中运行（CMakeLists.txt 里仅需一行 vsf_add_qa_target(...)）
cmake -S . -B build -G Ninja
cmake --build build --target vsf_qa

# 3. 直接对任意已生成的 compile_commands.json 跑增量检查
python3 script/qa/run_qa.py -p build --git-diff origin/master
```

---

## 2. `clang-tidy` 与 `clang-query` 能做什么、不能做什么

| 工具 | 擅长做什么（优先用它） | 做不到什么（交给其他层） |
|---|---|---|
| **`clang-tidy`** | 宏展开后的 C 语义与数据流缺陷（空指针解引用、未初始化读、死存储、`VSF_HAL_ASSERT` 副作用、重复分支），以及**禁用 API 黑名单**（`bugprone-unsafe-functions.CustomFunctions`，藏在多层宏里也能 100% 拦住）。 | 内置 `bugprone-infinite-loop` 会刻意跳过 `volatile` 寄存器和全局 flag；不做格式/注释/换行检查；不做链接期 ELF/内存检查。 |
| **`clang-query`** | 宏展开后的**结构与上下文感知 AST 规则**（如按函数名区分 `*_fifo_*` 与非 FIFO API 的硬件轮询循环、无超时死等、变长数组 VLA、可变 `static`、中断内调非 `FromISR` RTOS API、空 `if (cond);`、`.c` 内手写 `extern` 原型）。 | 不做深层路径敏感数据流/CFG 推理；看不到原始注释、缩进、`#include` 顺序和预处理前文本；无法替代真机硬件时序验证。 |

**与其他验证层的分工**：
- 代码格式 / 缩进 / `#include` 顺序 → `clang-format` / 文本格式检查
- 链接期 RAM / Flash / 栈空间布局 → ELF / `.map` / 链接脚本检查
- 硬件时序 / DMA 边界 / 状态机行为 → Quint 规约 + `vt seq` + 实板验证

---

## 3. 集成到你的项目工程（支持 1 / 2 / 3 层嵌套子模块）

无论 `vsf` 是顶层仓库，还是任意层级的嵌套子模块（如 `vsf/`、`deps/vsf/`、`sub/nested/vsf/`），用法完全一致。

### 3.1 CMake 工程（Host Clang 或 ARM / RISC-V GCC 交叉编译）

VSF 已内置 [`script/cmake/vsf_qa.cmake`](../cmake/vsf_qa.cmake)（引入 `script/cmake/vsf.cmake` 时自动加载），工程里只需**一行调用**：

```cmake
# 已 include vsf.cmake 的工程直接可用；独立 CMake 工程先加一行：
# include("${VSF_ROOT}/script/cmake/vsf_qa.cmake")

# PR 增量门禁（自动开启 compile_commands.json、自动加载外层 ${CMAKE_SOURCE_DIR}/.clang-qa.json、
# 自动为 arm-none-eabi-gcc / riscv32 透传 --target 与 --sysroot）
vsf_add_qa_target(
    NAME     vsf_qa
    GIT_DIFF origin/main
)

# 或显式指定要检查的驱动文件列表：
# vsf_add_qa_target(NAME hal_qa FILES path/to/spi.c path/to/i2c.c)
```

### 3.2 ESP-IDF 工程

`idf.py build` / `idf.py reconfigure` 默认就会生成 `build/compile_commands.json`：
```bash
idf.py reconfigure
python3 path/to/vsf/script/qa/run_qa.py -p build --git-root . --git-diff origin/main
```

### 3.3 非 CMake 工程（Makefile / IAR / Keil MDK）

- **Makefile**：Linux/macOS 用 `bear -- make`，Windows 用 `compiledb make` 生成 `compile_commands.json`，然后执行 `python3 path/to/vsf/script/qa/run_qa.py -p . <文件...>`。
- **IAR（`.ewp`）/ Keil MDK（`.uvprojx`）**：通过共享 CMake 工程生成 `compile_commands.json`，或将头文件搜索路径与宏定义导出为标准 `compile_commands.json` 后传 `-p <目录>`。

---

## 4. 如何添加更多规则（全程无需修改 `run_qa.py`）

### 方式 A：给现有 VSF 域（或全仓基线）加规则
1. **禁用 API / C 语义检查**：编辑根目录 `.clang-tidy`（全仓）或 `script/qa/domains/<域>/.clang-tidy`。
2. **Clang AST 结构规则**：在根目录 `.clang-query`（全仓）或 `script/qa/domains/<域>/rules.clang-query` 中追加多行缩进 matcher，并用 `# rule-msg:` 声明中文报错文案：
   ```text
   # rule-msg: my-new-rule: 清晰的中文违规说明与修复建议
   m <clang-query-matcher>.bind("my-new-rule")
   ```
3. 在 `test/qa/<域>/` 补正/负用例并执行 `python3 test/qa/test_qa.py`。

### 方式 B：在 VSF 中新增一个通用域（如 `eda`）
新建 `script/qa/domains/<域>/{.clang-tidy,rules.clang-query}`（`.clang-tidy` 写 `InheritParentConfig: true`），并在 `.clang-qa.json` 中注册路径匹配规则即可。

### 方式 C：在外部工程叠加项目专属规则（零修改 VSF 子模块）
在**项目根目录**新建 `.clang-qa.json`（`vsf_add_qa_target()` 会自动发现，命令行也可传 `--extra-config .clang-qa.json`），其中所有相对路径均按项目根目录解析：

```json
{
  "domains": {
    "hal_driver": {
      "paths": ["**/board/**/hal/**/*.c"],
      "extra_query_files": ["qa/my_chip_hal.clang-query"]
    },
    "app_eda": {
      "description": "应用层 EDA 事件处理规范",
      "paths": ["application.*/**/*.c"],
      "tidy_config": "qa/app_eda.clang-tidy",
      "query_files": ["qa/app_eda.clang-query"]
    }
  }
}
```

---

## 5. 行内豁免与共享硬件例外约定

- **`clang-tidy`**：标准 `// NOLINT(<check-name>)`
- **`clang-query`**：在告警行或其上一行写 `// vsf-qa: allow-<规则ID> (<非空具体原因>)`

常见合法硬件例外**必须**显式写明原因登记豁免：

- **共享硬件锁 / 全局引用计数（`hal-mutable-static`）**：
  HAL 驱动默认必须多实例安全，禁止文件级与函数内可变 `static`/全局变量（仅自动放行 `const` 常量/查表数组与外设实例对象 `vsf_(hw|real|sim)_*_t`）。极少数芯片确需跨实例共享 DMA/时钟控制器锁或引用计数时，按如下格式显式豁免：
  ```c
  static uint32_t __g_dma_clk_refcnt = 0; // vsf-qa: allow-hal-mutable-static (共用 DMA 时钟引用计数)
  ```
- **`init`/`disable` 中的 2 周期硬件时钟域同步（`non-fifo-hw-wait`）**：
  ```c
  for (uint32_t i = 0; i < 4u; i++) { // vsf-qa: allow-non-fifo-hw-wait (2 周期时钟域同步)
      if ((reg->sr & SYNC_BIT) == 0u) { break; }
  }
  ```

---

## 6. 目录结构参考

```text
<vsf-root>/
├── .clang-tidy                                 # 全仓 C 语义基线（IDE clangd 自动发现）
├── .clang-query                                # 全仓通用 Clang AST 基线（empty-conditional、extern-prototype-in-c）
├── .clang-qa.json                               # 内置多域注册表（目录 glob -> 规则）
├── script/cmake/vsf_qa.cmake                   # CMake 辅助函数：vsf_add_qa_target(...)
├── script/qa/
│   ├── run_qa.py                               # 通用零依赖执行器（支持 --extra-config 叠加）
│   ├── README.md / README_zh.md                # 中英文说明文档
│   └── domains/
│       ├── hal_driver/                         # HAL LV0 驱动规则（.clang-tidy + rules.clang-query）
│       └── eda/                                # VSF EDA 事件处理规则（.clang-tidy + rules.clang-query）
├── test/qa/                                    # 各域正/负自测样例
└── .github/workflows/clang-qa.yml              # GitHub Actions CI 工作流
```

# VSF Generic Multi-Domain Clang AST QA Gate

[中文文档 (README_zh.md)](README_zh.md)

Post-macro-expansion static QA framework built on **Clang's real frontend** (`clang-tidy` + `clang-query` + `compile_commands.json`), organized by extensible **domains** in [`.clang-qa.json`](../../.clang-qa.json).

## 1. Quick Start

```bash
# 1. Verify the QA gate itself (path routing + positive/negative AST self-tests)
python3 test/qa/test_qa.py

# 2. Run on a CMake project (one line in CMakeLists.txt via script/cmake/vsf_qa.cmake)
cmake -S . -B build -G Ninja
cmake --build build --target vsf_qa

# 3. Or invoke directly on any compile_commands.json
python3 script/qa/run_qa.py -p build --git-diff origin/master
```

---

## 2. What `clang-tidy` & `clang-query` Can and Cannot Do

| Tool | Good At (Use It For) | Cannot Do (Use Another Layer Instead) |
|---|---|---|
| **`clang-tidy`** | Post-macro-expansion C semantic & dataflow bugs (null deref, uninit reads, dead stores, `VSF_HAL_ASSERT` side effects, branch clones), plus **forbidden API blacklists** (`bugprone-unsafe-functions.CustomFunctions`, catches calls even inside macros). | Built-in `bugprone-infinite-loop` intentionally skips `volatile` registers and global flags; no formatting/comment/line-wrapping checks; no link-time ELF/memory checks. |
| **`clang-query`** | Post-macro-expansion **structural & context-aware AST rules** (e.g. `while`/`for`/`do` wait loops scoped by function name like `*_fifo_*` vs non-FIFO, VLAs, mutable non-`const` statics, non-`FromISR` calls inside ISRs, empty `if (cond);`, `extern` prototypes in `.c`). | No deep path-sensitive dataflow/CFG analysis; cannot inspect raw comments, whitespace, indentation, `#include` order, or pre-macro spelling; cannot verify runtime hardware timing. |

**Complement with other layers**:
- Formatting / whitespace / `#include` order → `clang-format` / text checks
- Link-time RAM / Flash / stack layout → ELF / `.map` / linker checks
- Hardware timing / DMA bounds / state-machine behavior → Quint specs + `vt seq` + real-board tests

---

## 3. Integrating Into Your Project (Including 1/2/3-Level Submodules)

Works identically whether `vsf` is the top-level repo or a nested submodule at any depth (e.g. `vsf/`, `deps/vsf/`, `sub/nested/vsf/`).

### 3.1 CMake Project (Host Clang or ARM / RISC-V GCC Cross-Compile)

VSF provides [`script/cmake/vsf_qa.cmake`](../cmake/vsf_qa.cmake) (automatically included by `script/cmake/vsf.cmake`). Integration is **one function call**:

```cmake
# Already available if your project includes vsf.cmake; otherwise:
# include("${VSF_ROOT}/script/cmake/vsf_qa.cmake")

# Incremental PR check (auto-enables compile_commands.json, auto-detects
# ${CMAKE_SOURCE_DIR}/.clang-qa.json, and auto-passes --target/--sysroot for ARM/RISC-V GCC)
vsf_add_qa_target(
    NAME     vsf_qa
    GIT_DIFF origin/main
)

# Or check an explicit list of driver files:
# vsf_add_qa_target(NAME hal_qa FILES path/to/spi.c path/to/i2c.c)
```

### 3.2 ESP-IDF Project

`idf.py build` / `idf.py reconfigure` automatically generates `build/compile_commands.json`:
```bash
idf.py reconfigure
python3 path/to/vsf/script/qa/run_qa.py -p build --git-root . --git-diff origin/main
```

### 3.3 Non-CMake Projects (Makefile / IAR / Keil MDK)

- **Makefile**: generate `compile_commands.json` via `bear -- make` (Linux/macOS) or `compiledb make` (Windows), then run `python3 path/to/vsf/script/qa/run_qa.py -p . <files...>`.
- **IAR (`.ewp`) / Keil MDK (`.uvprojx`)**: generate `compile_commands.json` from your shared CMake build, or export include paths/defines to a `compile_commands.json` JSON array and pass `-p <dir>`.

---

## 4. How to Add More Rules (No Changes to `run_qa.py` Needed)

### Path A: Add a rule to an existing VSF domain (or repo-wide baseline)
1. **Forbidden API / C semantic check**: edit `.clang-tidy` (repo-wide) or `script/qa/domains/<domain>/.clang-tidy`.
2. **Clang AST structural rule**: append a multi-line indented matcher to `.clang-query` (repo-wide) or `script/qa/domains/<domain>/rules.clang-query` with a custom message comment:
   ```text
   # rule-msg: my-new-rule: human-readable explanation of why this is forbidden
   m <clang-query-matcher>.bind("my-new-rule")
   ```
3. Add positive & negative cases under `test/qa/<domain>/` and run `python3 test/qa/test_qa.py`.

### Path B: Add a brand-new VSF domain (e.g. `eda`)
Create `script/qa/domains/<name>/{.clang-tidy,rules.clang-query}` (with `InheritParentConfig: true`) and register it in `.clang-qa.json`.

### Path C: Add project-specific rules in an external repo (zero edits to VSF submodule)
Create `.clang-qa.json` in your **project root** (auto-discovered by `vsf_add_qa_target()`, or pass `--extra-config .clang-qa.json`). All relative paths resolve against your project root:

```json
{
  "domains": {
    "hal_driver": {
      "paths": ["**/board/**/hal/**/*.c"],
      "extra_query_files": ["qa/my_chip_hal.clang-query"]
    },
    "app_eda": {
      "description": "Application EDA handler rules",
      "paths": ["application.*/**/*.c"],
      "tidy_config": "qa/app_eda.clang-tidy",
      "query_files": ["qa/app_eda.clang-query"]
    }
  }
}
```

---

## 5. Inline Exemptions & Shared-Hardware Exceptions

- **`clang-tidy`**: standard `// NOLINT(<check-name>)`
- **`clang-query`**: `// vsf-qa: allow-<rule-id> (<non-empty justification>)` on the flagged line or the line immediately above it.

Common legitimate hardware exceptions that **must** be explicitly documented:

- **Shared hardware lock / global reference count** (`hal-mutable-static`):
  HAL drivers must stay multi-instance safe — mutable file-scope or function-local `static` variables are forbidden by default (only `const` constants/tables and peripheral instance objects `vsf_(hw|real|sim)_*_t` are allowed). When a chip genuinely requires a shared DMA/clock controller lock or refcount across instances:
  ```c
  static uint32_t __g_dma_clk_refcnt = 0; // vsf-qa: allow-hal-mutable-static (shared DMA clock refcount)
  ```
- **2-cycle hardware clock-domain sync in `init`/`disable`** (`non-fifo-hw-wait`):
  ```c
  for (uint32_t i = 0; i < 4u; i++) { // vsf-qa: allow-non-fifo-hw-wait (2-cycle clock domain sync)
      if ((reg->sr & SYNC_BIT) == 0u) { break; }
  }
  ```

---

## 6. Directory Layout Reference

```text
<vsf-root>/
├── .clang-tidy                                 # Repo-wide C semantic baseline (auto-discovered by clangd/IDE)
├── .clang-query                                # Repo-wide Clang AST baseline (empty-conditional, extern-prototype-in-c)
├── .clang-qa.json                               # Built-in domain registry (path globs -> rules)
├── script/cmake/vsf_qa.cmake                   # CMake helper: vsf_add_qa_target(...)
├── script/qa/
│   ├── run_qa.py                               # Generic stdlib-only runner (supports --extra-config overlays)
│   ├── README.md
│   └── domains/
│       ├── hal_driver/                         # HAL LV0 driver rules (.clang-tidy + rules.clang-query)
│       └── eda/                                # VSF EDA event-handler rules (.clang-tidy + rules.clang-query)
├── test/qa/                                    # Positive/negative self-test fixtures per domain
└── .github/workflows/clang-qa.yml              # CI workflow
```

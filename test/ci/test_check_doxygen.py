#!/usr/bin/env python3
"""Self-tests for VSF 3-layer Doxygen CI checker (`test/ci/check_doxygen.py`)."""

from __future__ import annotations

import shutil
import tempfile
import unittest
from pathlib import Path

import check_doxygen as cd


class TestCheckDoxygen(unittest.TestCase):
    def test_extract_doc_return_type(self) -> None:
        self.assertEqual(cd.extract_doc_return_type("uint_fast32_t: current tick"), "uint_fast32_t")
        self.assertEqual(cd.extract_doc_return_type("vsf_systimer_tick_t: ms"), "vsf_systimer_tick_t")
        self.assertEqual(cd.extract_doc_return_type("const uint8_t*: ptr"), "const uint8_t *")
        self.assertEqual(cd.extract_doc_return_type("[vsf_err_t] status"), "vsf_err_t")
        # English prose and constants must NOT be misparsed as C types
        self.assertIsNone(cd.extract_doc_return_type("VSF_ERR_NONE on success"))
        self.assertIsNone(cd.extract_doc_return_type("true if ready, false otherwise"))
        self.assertIsNone(cd.extract_doc_return_type("pointer to the allocated block"))

    def test_line_lang_section_block_and_line_comments(self) -> None:
        block = [
            "/**",
            " * \\~english",
            " * @brief Foo",
            " * @param x desc",
            " * \\~chinese",
            " * @brief Bar",
            " * @param x desc",
            " */",
        ]
        self.assertEqual(cd.line_lang_section(block, 4), (1, "english"))
        self.assertEqual(cd.line_lang_section(block, 7), (1, "chinese"))

        line_blk = [
            "    //! \\~english",
            "    //! @brief Failed",
            "    //! \\~chinese",
            "    //! @brief 失败",
        ]
        self.assertEqual(cd.line_lang_section(line_blk, 2), (1, "english"))
        self.assertEqual(cd.line_lang_section(line_blk, 4), (1, "chinese"))

    def test_ast_layer_catches_macro_and_func_return_drift(self) -> None:
        with tempfile.TemporaryDirectory(prefix="vsf_dox_ut_") as td_str:
            root = Path(td_str)
            hdr = root / "source" / "kernel" / "sample.h"
            hdr.parent.mkdir(parents=True, exist_ok=True)
            hdr.write_text(
                """\
#ifndef __SAMPLE_H__
#define __SAMPLE_H__
#include <stdint.h>
typedef uint32_t vsf_systimer_tick_t;

extern vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick);

/**
 * \\~english
 * @brief Get ms
 * @return uint_fast32_t: drifted return type
 * \\~chinese
 * @brief 获取毫秒
 * @return uint_fast32_t: 漂移返回类型
 */
#define vsf_systimer_get_ms() vsf_systimer_tick_to_ms(0)

/**
 * \\~english
 * @brief Direct function drift
 * @return uint32_t: wrong type
 * \\~chinese
 * @brief 直接函数漂移
 * @return vsf_systimer_tick_t: right type in zh
 */
extern vsf_systimer_tick_t vsf_direct_tick(void);

/**
 * \\~english
 * @brief Clean function
 * @return vsf_systimer_tick_t: matches prototype
 * \\~chinese
 * @brief 正确函数
 * @return vsf_systimer_tick_t: 与原型一致
 */
extern vsf_systimer_tick_t vsf_clean_tick(void);

/**
 * \\~english
 * @brief Macro with param drift
 * @param[in] wrong_name: does not match
 */
#define vsf_macro_bad(actual_name) ((void)(actual_name))
#endif
""",
                encoding="utf-8",
            )
            findings = cd.run_ast_layer(root, ("source/kernel",), {})
            cats = [(f.category, f.symbol, f.line) for f in findings]
            # Macro return drift (en + zh)
            self.assertIn(("return-type-drift", "vsf_systimer_get_ms", 11), cats)
            self.assertIn(("return-type-drift", "vsf_systimer_get_ms", 14), cats)
            # Direct function return drift (en) + bilingual mismatch (zh)
            self.assertIn(("return-type-drift", "vsf_direct_tick", 21), cats)
            self.assertIn(("bilingual-return-drift", "vsf_direct_tick", 24), cats)
            # Macro param drift
            self.assertIn(("macro-param-drift", "vsf_macro_bad", 41), cats)
            # Clean function produces 0 findings
            self.assertFalse(any(f.symbol == "vsf_clean_tick" for f in findings))

    def test_clang_layer_real_vsf_smoke(self) -> None:
        clang_bin = shutil.which("clang")
        if not clang_bin:
            self.skipTest("clang not installed")
        vsf_root = Path(__file__).resolve().parents[2]
        if not (vsf_root / "source" / "vsf.h").is_file():
            self.skipTest("not running inside full VSF repo")
        l1, ast_funcs, compile_errors = cd.run_clang_layer(
            vsf_root, ("source/kernel",), clang_bin, dump_ast=True
        )
        self.assertEqual(compile_errors, 0)
        self.assertGreater(len(ast_funcs), 100)
        self.assertIn("vsf_systimer_tick_to_ms", ast_funcs)
        self.assertEqual(ast_funcs["vsf_systimer_tick_to_ms"][0], "vsf_systimer_tick_t")


if __name__ == "__main__":
    unittest.main()

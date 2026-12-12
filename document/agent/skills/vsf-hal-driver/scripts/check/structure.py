#!/usr/bin/env python3
"""
Data-driven structural check for VSF HAL driver files (multi-track aware).
Reads peripheral-specific rules from scripts/check-specs/<periph>.yml.

Usage:
    structure.py --periph usart --side header [--arch-type auto] uart.h
    structure.py --periph gpio --side source [--arch-type baremetal] gpio.c

Exit: 0=pass, 1=errors, 2=warnings
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

# Bootstrap: ensure scripts/ is on sys.path so _lib is importable
_SCRIPTS_DIR = Path(__file__).parent.parent.resolve()
if str(_SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPTS_DIR))

try:
    import yaml  # type: ignore[reportMissingModuleSource]
except ImportError:
    print("Error: pyyaml required. Install with: pip install pyyaml", file=sys.stderr)
    sys.exit(1)

from _lib.checker import ARCH_TYPES, ResultAccumulator, detect_arch_type, extract_functions


def load_spec(periph: str, script_dir: Path) -> dict:
    spec_dir = script_dir.parent / "check-specs"
    spec_file = spec_dir / f"{periph}.yml"
    if not spec_file.is_file():
        for f in spec_dir.glob("*.yml"):
            data = yaml.safe_load(f.read_text(encoding="utf-8"))
            if data.get("periph") == periph or data.get("api_prefix") == periph:
                return data
        raise FileNotFoundError(f"No spec found for peripheral '{periph}'")
    return yaml.safe_load(spec_file.read_text(encoding="utf-8"))


def _format_irq_macro(spec: dict, bit: str) -> str:
    fmt = spec.get("irq_prefix_fmt")
    if fmt:
        return fmt.format(bit=bit)
    if "irq_prefix" in spec:
        return f"{spec['irq_prefix']}{bit}"
    upper = spec.get("api_prefix", spec["periph"]).upper()
    return f"VSF_{upper}_IRQ_MASK_{bit}"


def check_header(path: str, spec: dict, arch_type: str = "baremetal") -> ResultAccumulator:
    text = Path(path).read_text(encoding="utf-8", errors="replace")
    r = ResultAccumulator()

    def has(pattern: str) -> bool:
        return bool(re.search(pattern, text, re.MULTILINE))

    is_ipcore = bool(re.search(r"#include\s+.*IPCore/", text))
    is_ipcore_impl = "/IPCore/" in path.replace("\\", "/")
    is_host_sim = arch_type == "host_sim"

    if is_ipcore:
        print("  INFO: chip header using IPCore — type/enum checks delegated")
    if is_ipcore_impl:
        print("  INFO: IPCore implementation — checks not applicable")
    if is_host_sim:
        print("  INFO: host_sim track — REIMPLEMENT_TYPE_* forbidden; template types inherited")

    # ── Guard ──
    guard_pat = spec.get("guard_pattern", "")
    guard = spec.get("guard", "")
    if guard_pat:
        if has(guard_pat):
            r.say("OK", f"guard pattern matched ({spec['periph']})")
        else:
            r.say("FAIL", f"missing guard matching {guard_pat}")
    elif guard:
        if has(rf"{re.escape(guard)}\s*==\s*ENABLED"):
            r.say("OK", f"{guard} guard")
        else:
            r.say("FAIL", f"missing {guard} == ENABLED guard")

    # ── host_sim must NOT reimplement types ──
    reimpl_matches = re.findall(
        r"^\s*#\s*define\s+(VSF_[A-Z0-9_]+_CFG_REIMPLEMENT_TYPE_[A-Z0-9_]+)\s+ENABLED\b",
        text,
        re.MULTILINE,
    )
    if is_host_sim:
        if reimpl_matches:
            for m in reimpl_matches:
                r.say("FAIL", f"host_sim driver must not define {m} == ENABLED")
        else:
            r.say("OK", "no REIMPLEMENT_TYPE_* macros enabled (host_sim compliant)")

    # ── Template include ──
    tpl = spec.get("template_include", "")
    if tpl:
        if has(rf"#include.*{re.escape(tpl)}"):
            r.say("OK", f"{tpl} included")
        elif is_ipcore:
            r.say("OK", "types provided by IPCore header include")
        elif has(r"#include.*vsf_template_hal_driver\.h"):
            r.say("OK", "vsf_template_hal_driver.h included (template via driver.h)")
        else:
            r.say("WARN", f"missing #include {tpl} (OK if types from driver.h)")

    if is_host_sim:
        # host_sim headers intentionally omit reimplemented enums/types
        return r

    # ── irq_mask_t ──
    irq_mask = spec.get("irq_mask_t", "")
    if irq_mask:
        if has(re.escape(irq_mask)):
            r.say("OK", f"{irq_mask} defined")
        elif is_ipcore:
            pass
        else:
            r.say("WARN", f"{irq_mask} not found (OK if inherited from template)")

    # ── IRQ bits ──
    reimpl_irq = bool(re.search(r"_CFG_REIMPLEMENT_TYPE_IRQ_MASK\s+ENABLED", text))
    if not is_ipcore and (reimpl_irq or arch_type == "baremetal"):
        for bit in spec.get("required_irq_bits", []):
            macro = _format_irq_macro(spec, bit)
            if has(re.escape(macro)):
                r.say("OK", f"{macro}")
            elif not reimpl_irq and arch_type == "rtos_hosted":
                r.say("OK", f"{macro} inherited from template")
            else:
                r.say("FAIL", f"{macro} not found")
        for bit in spec.get("warn_irq_bits", []):
            macro = _format_irq_macro(spec, bit)
            if has(re.escape(macro)):
                r.say("OK", f"{macro}")
            else:
                r.say("WARN", f"{macro} not found")

    # ── Mode bits ──
    reimpl_mode = bool(re.search(r"_CFG_REIMPLEMENT_TYPE_MODE\s+ENABLED", text))
    if not is_ipcore and (reimpl_mode or arch_type == "baremetal"):
        for bit in spec.get("required_modes", []):
            if has(re.escape(bit)):
                r.say("OK", f"{bit}")
            elif not reimpl_mode and arch_type == "rtos_hosted":
                r.say("OK", f"{bit} inherited from template")
            else:
                r.say("FAIL", f"mandatory mode bit {bit} not found")
        for bit in spec.get("warn_modes", []):
            if has(re.escape(bit)):
                r.say("OK", f"{bit}")
            else:
                r.say("WARN", f"{bit} not found")

    # ── isr_t ──
    isr = spec.get("isr_t", "")
    if isr:
        if has(re.escape(isr)):
            r.say("OK", f"{isr} defined")
        elif not is_ipcore:
            r.say("WARN", f"{isr} not found (OK if inherited from template)")

    def has_define(macro: str) -> bool:
        return bool(re.search(rf"^\s*#\s*define\s+{re.escape(macro)}\b", text, re.MULTILINE))

    # ── Non-mandatory IRQ #defines (skip for IPCore) ──
    if not is_ipcore:
        for macro in spec.get("warn_irq_defines", []):
            if has_define(macro):
                r.say("OK", f"{macro} #define present")
            else:
                r.say("WARN", f"{macro} #define not found (VSF treats as unsupported)")

    # ── CTRL #defines (skip for IPCore) ──
    if not (is_ipcore or is_ipcore_impl):
        for macro in spec.get("warn_ctrl_defines", []):
            if has_define(macro):
                r.say("OK", f"{macro} with #define")
            else:
                r.say("WARN", f"{macro} missing #define")

    return r


def check_source(path: str, spec: dict, arch_type: str = "baremetal") -> ResultAccumulator:
    text = Path(path).read_text(encoding="utf-8", errors="replace")
    src = spec.get("source", {})
    r = ResultAccumulator()

    def has(pattern: str) -> bool:
        return bool(re.search(pattern, text, re.MULTILINE))

    # ── Guard ──
    guard_pat = spec.get("guard_pattern", "")
    guard = spec.get("guard", "")
    if guard_pat:
        if has(guard_pat):
            r.say("OK", f"guard pattern matched ({spec['periph']})")
        else:
            r.say("FAIL", f"missing guard matching {guard_pat}")
    elif guard:
        if has(rf"{re.escape(guard)}\s*==\s*ENABLED"):
            r.say("OK", f"{guard} guard")
        else:
            r.say("FAIL", f"missing {guard} == ENABLED guard")

    api_prefix = spec.get("api_prefix", spec["periph"])
    sibling_h = Path(path).with_suffix(".h")
    sibling_h_text = sibling_h.read_text(encoding="utf-8", errors="replace") if sibling_h.is_file() else ""
    sim_struct_pat = (
        rf"(?:vsf_class\s*\(\s*vsf_sim_{re.escape(api_prefix)}_t\s*\)"
        rf"|typedef\s+struct\s+vsf_sim_{re.escape(api_prefix)}_t)"
    )
    has_sim_struct = False
    if arch_type == "host_sim":
        if re.search(sim_struct_pat, text, re.MULTILINE):
            has_sim_struct = True
        elif (
            sibling_h_text
            and re.search(sim_struct_pat, sibling_h_text, re.MULTILINE)
            and has(rf"\bvsf_sim_{re.escape(api_prefix)}_t\b")
        ):
            has_sim_struct = True

    # ── Driver struct ──
    struct_pat = src.get("struct_pattern", "")
    if struct_pat:
        if has(struct_pat):
            r.say("OK", f"driver {spec['periph']} struct defined")
        elif has_sim_struct:
            r.say("OK", f"host_sim driver struct vsf_sim_{api_prefix}_t defined")
        elif has(rf"implement\(vsf_\w+_{re.escape(spec['periph'])}_t\)"):
            r.say("OK", "IPCore-based struct (implement pattern)")
        else:
            r.say("FAIL", f"missing {spec['periph']} struct or IPCore implement pattern")

    # ── Required APIs ──
    for api in src.get("required_apis", []):
        if has(re.escape(api)):
            r.say("OK", f"implements _{api}")
        else:
            r.say("FAIL", f"missing _{api}")

    # ── Required API groups (any_of alternatives) ──
    for group in src.get("required_api_groups", []):
        group_name = group["name"]
        branches = group.get("any_of", [])
        satisfied_by = None
        for branch in branches:
            if all(has(rf"{re.escape(api)}\b") for api in branch):
                satisfied_by = branch
                break
        if satisfied_by is not None:
            r.say("OK", f"{group_name} satisfied by {', '.join(f'_{a}' for a in satisfied_by)}")
        else:
            opts = " or ".join(" + ".join(f"_{a}" for a in b) for b in branches)
            r.say("FAIL", f"missing {group_name} (need {opts})")

    # ── Lifecycle APIs (template may provide defaults) ──
    for api in src.get("lifecycle_apis", []):
        if has(re.escape(api)):
            r.say("OK", f"implements _{api}")
        else:
            r.say("WARN", f"missing _{api} (OK if template default used)")

    # ── Optional API groups ──
    for group in src.get("optional_api_groups", []):
        group_name = group["name"]
        apis = group["apis"]
        found = [a for a in apis if has(re.escape(a))]
        if found:
            r.say("OK", f"{group_name} API present ({', '.join(found)})")
        else:
            level = group.get("level", "WARN")
            r.say(level, f"no {group_name} API found")

    # ── Instance instantiation (or host_sim dynamic vtable) ──
    imp_lv0_pats = src.get("imp_lv0_patterns", [])
    imp_lv0 = src.get("imp_lv0", "")
    has_imp_lv0 = bool(
        (imp_lv0_pats and any(has(re.escape(p)) for p in imp_lv0_pats))
        or (imp_lv0 and has(re.escape(imp_lv0)))
    )
    vtable_pat = rf"\bvsf_{re.escape(api_prefix)}_op_t\b"
    has_host_sim_vtable = arch_type == "host_sim" and has(vtable_pat) and not has_imp_lv0

    if has_host_sim_vtable:
        r.say("OK", f"host_sim dynamic vtable vsf_{api_prefix}_op_t defined")
    else:
        if imp_lv0_pats:
            matched_pats = [p for p in imp_lv0_pats if has(re.escape(p))]
            if matched_pats:
                r.say("OK", f"instance instantiation matched ({', '.join(matched_pats)})")
            else:
                r.say("WARN", f"no instantiation macro ({', '.join(imp_lv0_pats)}) in this file")
        elif imp_lv0:
            if has(re.escape(imp_lv0)):
                r.say("OK", f"{imp_lv0} defined")
            elif arch_type == "host_sim":
                r.say("FAIL", f"missing {imp_lv0} instance instantiation or vsf_{api_prefix}_op_t vtable")
            else:
                r.say("FAIL", f"missing {imp_lv0} instance instantiation")

        # ── Template include ──
        tpl_inc = src.get("template_inc", "")
        if tpl_inc:
            if has(re.escape(tpl_inc)):
                r.say("OK", f"{tpl_inc} included")
            else:
                r.say("FAIL", f'missing #include "...{tpl_inc}"')

        # ── Prefix config ──
        for pref in src.get("prefix_macros", []):
            if has(re.escape(pref)):
                r.say("OK", f"{pref} defined")
            else:
                r.say("FAIL", f"missing {pref}")

    # ── IRQHandler (baremetal only; rtos_hosted / host_sim use callbacks/threads) ──
    if arch_type == "baremetal":
        count = len(re.findall(r"(?:_IRQHandler|VSF_HW_INTERRUPT)", text))
        if count:
            r.say("OK", f"{count} IRQ handler macro(s)/symbol(s) found")
        else:
            r.say("WARN", "no IRQHandler found (OK if IPCore dispatch used)")
    else:
        r.say("OK", f"{arch_type} track: baremetal _IRQHandler check skipped")

    # ── Unimplemented API convention ──
    api_prefix = spec.get("api_prefix", spec["periph"])
    for func in extract_functions(text):
        name = func["name"]
        if api_prefix not in name:
            continue
        body = func["body"]
        lines = [
            ln.strip()
            for ln in body.splitlines()
            if ln.strip() and not ln.strip().startswith("//")
        ]
        if len(lines) > 5:
            continue

        has_assert = "VSF_HAL_ASSERT(0)" in body or "VSF_HAL_ASSERT(false)" in body
        returns_none = "return VSF_ERR_NONE;" in body
        returns_not_support = "return VSF_ERR_NOT_SUPPORT;" in body
        returns_fail = "return VSF_ERR_FAIL;" in body
        returns_zero = bool(re.search(r"return\s+0\s*;", body))

        if not (has_assert or returns_none or returns_not_support or returns_fail or returns_zero):
            continue
        if any(kw in body for kw in ["reg->", "NVIC_", "if ", "while ", "for ", "switch "]):
            continue

        if returns_none:
            if not has_assert:
                r.say("WARN" if arch_type != "baremetal" else "FAIL",
                      f"stub {name} returns VSF_ERR_NONE without VSF_HAL_ASSERT(0)")
            else:
                r.say("FAIL", f"stub {name} has VSF_HAL_ASSERT(0) but returns VSF_ERR_NONE — should return VSF_ERR_NOT_SUPPORT")
        elif returns_not_support:
            if not has_assert:
                r.say("WARN", f"stub {name} returns VSF_ERR_NOT_SUPPORT without VSF_HAL_ASSERT(0)")
        elif returns_zero:
            if not has_assert:
                r.say("FAIL", f"stub {name} returns 0 without VSF_HAL_ASSERT(0)")
        elif returns_fail and not has_assert:
            r.say("WARN", f"stub {name} returns VSF_ERR_FAIL without VSF_HAL_ASSERT(0)")

    # ── Peripheral-specific checks ──
    if spec.get("periph") == "gpio":
        is_gpio_driver = "/gpio/" in str(path).replace("\\", "/") or Path(path).name.startswith("gpio.")
        if not is_gpio_driver:
            for pat in [r"gpio_set_function\b", r"io_bank0_hw\s*->", r"pads_bank0_hw\s*->"]:
                if has(pat):
                    r.say("WARN", f"pinmux register access in non-GPIO file: {pat}")

    return r


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Data-driven VSF HAL driver structural check (multi-track aware)."
    )
    parser.add_argument("--periph", required=True, help="Peripheral name (e.g. usart, gpio, spi, dma, exti, flash, usb)")
    parser.add_argument("--side", required=True, choices=["header", "source"], help="Which side to check")
    parser.add_argument(
        "--arch-type",
        choices=(*ARCH_TYPES, "auto"),
        default="auto",
        help="Architecture track (baremetal, rtos_hosted, host_sim, auto). Default: auto.",
    )
    parser.add_argument("file", help="Path to the driver file")
    args = parser.parse_args()

    script_dir = Path(__file__).parent.resolve()

    try:
        spec = load_spec(args.periph, script_dir)
    except FileNotFoundError as err:
        print(f"FAIL: {err}", file=sys.stderr)
        sys.exit(1)
    except yaml.YAMLError as err:
        print(f"FAIL: YAML parse error: {err}", file=sys.stderr)
        sys.exit(1)

    path = Path(args.file)
    if not path.is_file():
        print(f"FAIL: file not found: {path}")
        sys.exit(1)

    text = path.read_text(encoding="utf-8", errors="replace")
    resolved_arch = detect_arch_type(path, text) if args.arch_type == "auto" else args.arch_type

    print(f"=== Checking {path} ({args.periph} {args.side}, arch={resolved_arch}) ===")

    if args.side == "header":
        result = check_header(str(path), spec, arch_type=resolved_arch)
    else:
        result = check_source(str(path), spec, arch_type=resolved_arch)

    sys.exit(result.finalize())


if __name__ == "__main__":
    sys.exit(main())

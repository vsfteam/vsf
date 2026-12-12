#!/usr/bin/env python3
"""
Cross-file port completeness auditor (multi-track aware).

Scans a chip/platform driver directory and reports structural gaps across:
- device.h (declarations; supports series `common/` layout)
- driver .h/.c files (existence)
- driver.h (template blocks and include order)
- vsf_usr_cfg.h (enable flags)
- track-specific invariants (baremetal NVIC/MASK vs rtos_hosted vs host_sim)

Usage:
    audit.py --chip Artery/AT32F402_405 [--arch-type auto] [--driver-dir source/hal/driver]
             [--board-dir board/...] [--vsf-usr-cfg path/to/vsf_usr_cfg.h]

Exit codes:
    0 = clean
    1 = errors (gaps that prevent compilation or violate hard contract)
    2 = warnings (suspicious but compilable)
    3 = script error
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

_SCRIPTS_DIR = Path(__file__).parent.parent.resolve()
if str(_SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPTS_DIR))

try:
    import yaml  # type: ignore[reportMissingModuleSource]
except ImportError:
    print("Error: pyyaml required. Install with: pip install pyyaml", file=sys.stderr)
    sys.exit(3)

from _lib.checker import ARCH_TYPES, detect_arch_type

_SCRIPT_DIR = Path(__file__).parent.resolve()


def _load_registry() -> dict[str, dict]:
    reg_file = _SCRIPT_DIR.parent / "peripheral-registry.yml"
    if reg_file.is_file():
        return yaml.safe_load(reg_file.read_text(encoding="utf-8")) or {}
    return {}


_REGISTRY = _load_registry()


def _macro_suffix(short: str) -> str:
    return _REGISTRY.get(short, {}).get("macro_suffix", short.upper())


def _short_from_upper(upper: str, files: set[str] | None = None) -> str | None:
    if upper == "GPIO_PORT":
        return "gpio"
    matches = [short for short, info in _REGISTRY.items() if info.get("macro_suffix") == upper]
    if files:
        for m in matches:
            if m in files:
                return m
    for short, info in _REGISTRY.items():
        if info.get("macro_suffix") == upper and info.get("template_dir") == short:
            return short
    return matches[0] if matches else None


def _is_usb_stack_guard(short: str) -> bool:
    return bool(_REGISTRY.get(short, {}).get("usb_stack_guard", False))


def scan_device_h(device_h: Path, files: set[str] | None = None) -> dict[str, dict]:
    """Parse device.h for VSF_HW_*_COUNT / _MASK declarations and IRQN macro values."""
    text = device_h.read_text(encoding="utf-8", errors="replace")
    results: dict[str, dict] = {}

    count_re = re.compile(
        r"^\s*#\s*define\s+VSF_HW_([A-Z0-9_]+)_(COUNT|PORT_COUNT)\s+(\d+)",
        re.MULTILINE,
    )
    for m in count_re.finditer(text):
        upper = m.group(1)
        kind = m.group(2)
        if upper.endswith(("_PIN", "_CHANNEL")) or re.search(r"(?:PORT|CHANNEL|IRQ)\d+$", upper):
            continue
        if kind == "PORT_COUNT" and upper == "GPIO":
            upper = "GPIO_PORT"
        count = int(m.group(3))
        short = _short_from_upper(upper, files)
        if short is None:
            continue
        results[short] = {"count": count, "kind": kind, "upper": "GPIO" if upper == "GPIO_PORT" else upper}

    mask_re = re.compile(
        r"^\s*#\s*define\s+VSF_HW_([A-Z0-9_]+)_(MASK|PORT_MASK)\s+(0x[0-9A-Fa-f]+|\d+)",
        re.MULTILINE,
    )
    for m in mask_re.finditer(text):
        upper = m.group(1)
        kind = m.group(2)
        if upper.endswith(("_PIN", "_CHANNEL")) or re.search(r"(?:PORT|CHANNEL|IRQ)\d+$", upper):
            continue
        if kind == "PORT_MASK" and upper == "GPIO":
            upper = "GPIO_PORT"
        short = _short_from_upper(upper, files)
        if short is None:
            continue
        if short not in results:
            val_str = m.group(3)
            val = int(val_str, 16) if val_str.lower().startswith("0x") else int(val_str)
            cnt = bin(val).count("1") if val > 0 else 1
            results[short] = {"count": cnt, "kind": kind, "upper": "GPIO" if upper == "GPIO_PORT" else upper}

    inst_re = re.compile(
        r"^\s*#\s*define\s+VSF_HW_([A-Z0-9_]+?)\d+_IRQN\s+",
        re.MULTILINE,
    )
    for m in inst_re.finditer(text):
        upper = m.group(1)
        if "_" in upper and upper not in ("USB_OTG",):
            continue
        short = _short_from_upper(upper, files)
        if short is None:
            continue
        if short not in results:
            results[short] = {"count": 1, "kind": "instance", "upper": upper}

    return results


def scan_device_h_irqn_values(device_h: Path, files: set[str] | None = None) -> dict[str, list[str]]:
    """Parse device.h for VSF_HW_<P><N>_IRQN macro values."""
    text = device_h.read_text(encoding="utf-8", errors="replace")
    irqn_re = re.compile(
        r"^\s*#\s*define\s+VSF_HW_([A-Z0-9_]+?)\d+_IRQN\s+([A-Za-z_][A-Za-z0-9_]*)",
        re.MULTILINE,
    )
    periph_irqns: dict[str, list[str]] = {}
    for m in irqn_re.finditer(text):
        upper = m.group(1)
        if "_" in upper and upper not in ("USB_OTG",):
            continue
        bare_name = m.group(2)
        short = _short_from_upper(upper, files)
        if short is None:
            continue
        periph_irqns.setdefault(short, []).append(bare_name)
    return periph_irqns


def scan_driver_h(driver_h: Path) -> set[str]:
    """Find which peripherals have template blocks in driver.h."""
    text = driver_h.read_text(encoding="utf-8", errors="replace")
    found: set[str] = set()
    for m in re.finditer(r"#if\s+VSF_HAL_USE_([A-Z0-9_]+)\s*==\s*ENABLED", text):
        upper = m.group(1)
        short = _short_from_upper(upper) or upper.lower()
        found.add(short)
    if "usb/usb.h" in text:
        found.add("usb")
    return found


def scan_vsf_usr_cfg(cfg_path: Path) -> set[str]:
    """Find which VSF_HAL_USE_* are ENABLED in vsf_usr_cfg.h."""
    text = cfg_path.read_text(encoding="utf-8", errors="replace")
    enabled: set[str] = set()
    for m in re.finditer(
        r"^\s*#\s*define\s+VSF_HAL_USE_([A-Z0-9_]+)\s+ENABLED", text, re.MULTILINE
    ):
        upper = m.group(1)
        short = _short_from_upper(upper) or upper.lower()
        enabled.add(short)
    return enabled


def scan_peripheral_files(periph_dirs: Path | list[Path]) -> set[str]:
    """Find which peripheral subdirectories exist with .h/.c files."""
    dirs = [periph_dirs] if isinstance(periph_dirs, Path) else periph_dirs
    found: set[str] = set()
    for chip_dir in dirs:
        if not chip_dir.exists():
            continue
        for subdir in chip_dir.iterdir():
            if not subdir.is_dir() or subdir.name == "vendor":
                continue
            if any(f.suffix in (".h", ".c") for f in subdir.iterdir() if f.is_file()):
                found.add(subdir.name)
    return found


def check_init_wiring(
    periph_dirs: Path | list[Path],
    declarations: dict[str, dict],
    board_dir: Path | None,
) -> list[tuple[str, str]]:
    """Soft check: each declared peripheral should have at least one reference."""
    dirs = [periph_dirs] if isinstance(periph_dirs, Path) else periph_dirs
    findings: list[tuple[str, str]] = []
    scan_files: list[Path] = []

    if board_dir and board_dir.exists():
        scan_files.extend(board_dir.rglob("*.c"))
        scan_files.extend(board_dir.rglob("*.h"))

    for chip_dir in dirs:
        if chip_dir.exists():
            for hfile in chip_dir.rglob("*.h"):
                if "vendor" not in hfile.parts:
                    scan_files.append(hfile)

    if not scan_files:
        return findings

    _no_init_wiring_check = frozenset({
        "rtc", "wdt", "wwdt", "adc", "pwm", "timer", "spi", "dma",
        "ram", "flash", "exti", "usb", "dac", "rng", "sdio", "i2s", "eth",
    })

    for short, info in declarations.items():
        if info["count"] == 0 or short in _no_init_wiring_check:
            continue

        api_names = [short]
        my_info = _REGISTRY.get(short, {})
        my_tpl = my_info.get("template_dir", short)
        if my_tpl != short:
            api_names.append(my_tpl)
        my_suffix = _macro_suffix(short)
        for other_short, rinfo in _REGISTRY.items():
            if other_short != short and rinfo.get("macro_suffix") == my_suffix:
                api_names.append(other_short)
                other_tpl = rinfo.get("template_dir", other_short)
                if other_tpl != other_short:
                    api_names.append(other_tpl)

        candidates = []
        for name in api_names:
            candidates.extend([rf"vsf_hw_{name}\d+", rf"vsf_hw_{name}_t"])

        found = False
        for cfile in scan_files:
            text = cfile.read_text(encoding="utf-8", errors="replace")
            if any(re.search(pat, text) for pat in candidates):
                found = True
                break

        if not found:
            findings.append((short, f"no call site for vsf_hw_{short}* in scanned board/driver code"))

    return findings


def check_include_convention(periph_dirs: Path | list[Path], arch_type: str = "baremetal") -> list[tuple[Path, str]]:
    """Check that .c files include hal/driver/vendor_driver.h, not bare chip headers."""
    dirs = [periph_dirs] if isinstance(periph_dirs, Path) else periph_dirs
    findings: list[tuple[Path, str]] = []
    if arch_type != "baremetal":
        return findings

    bare_chip_re = re.compile(r'#\s*include\s+"[A-Z][A-Za-z0-9_]*\.h"')
    exempt_names = {"device.h", "driver.c", "driver.h", "__device.h", "common.h", "__common.h"}
    exempt_prefixes = ("startup_",)

    for chip_dir in dirs:
        if not chip_dir.exists():
            continue
        for cfile in chip_dir.rglob("*.c"):
            if "vendor" in cfile.parts:
                continue
            if cfile.name in exempt_names or cfile.name.startswith(exempt_prefixes):
                continue
            text = cfile.read_text(encoding="utf-8", errors="replace")
            for m in bare_chip_re.finditer(text):
                inc = m.group(0)
                if "hardware/structs/" in inc or "hardware/regs/" in inc:
                    continue
                if "vendor_driver.h" in inc or "vsf_hal.h" in inc or "vsf_hal_cfg.h" in inc:
                    continue
                findings.append((cfile, inc))

    return findings


def check_irqn_usage(
    periph_dirs: Path | list[Path],
    periph_irqns: dict[str, list[str]],
) -> list[tuple[str, str]]:
    """Verify driver .c files use device.h IRQN macros rather than bare vendor IRQ names."""
    dirs = [periph_dirs] if isinstance(periph_dirs, Path) else periph_dirs
    findings: list[tuple[str, str]] = []

    for short, bare_names in periph_irqns.items():
        c_file = None
        for d in dirs:
            cand = d / short / f"{short}.c"
            if cand.is_file():
                c_file = cand
                break
        if c_file is None:
            continue

        text = c_file.read_text(encoding="utf-8", errors="replace")
        uses_vsf_macros = bool(
            re.search(r"VSF_HW_" + re.escape(short.upper()) + r"\d*_IRQN", text)
            or re.search(r"VSF_MCONNECT.*_IRQN", text, re.DOTALL)
        )
        has_irqn_field = bool(re.search(r"\.irqn\b|\.(?:event|error)_irqn\b", text))
        if uses_vsf_macros or has_irqn_field:
            continue

        uses_nvic = bool(re.search(r"\bNVIC_(SetPriority|EnableIRQ|DisableIRQ)\b", text))
        if not uses_nvic:
            continue

        for bare in bare_names:
            if re.search(r"\b" + re.escape(bare) + r"\b", text):
                findings.append((
                    short,
                    f"{c_file.name} uses bare IRQ name `{bare}` — "
                    f"reference VSF_HW_{short.upper()}*_IRQN via VSF_MCONNECT in IMP_LV0",
                ))
                break

    return findings


def check_driver_h_includes(driver_h: Path, files: set[str]) -> list[tuple[str, str]]:
    """Check that driver.h includes each peripheral header before its template block."""
    findings: list[tuple[str, str]] = []
    if not driver_h.is_file():
        return findings

    text = driver_h.read_text(encoding="utf-8", errors="replace")
    for short in sorted(files):
        h_file = f"{short}/{short}.h"
        if _is_usb_stack_guard(short):
            continue
        block_re = re.compile(
            rf"#if\s+VSF_HAL_USE_{_macro_suffix(short)}\s*==\s*ENABLED",
            re.MULTILINE,
        )
        for m in block_re.finditer(text):
            before = text[: m.start()]
            if h_file not in before:
                findings.append((
                    short,
                    f"{h_file} not included before #if VSF_HAL_USE_{_macro_suffix(short)} in {driver_h.name}",
                ))
            break
    return findings


def check_device_h_mask(device_h: Path, declarations: dict[str, dict], files: set[str]) -> list[tuple[str, str]]:
    """Check that every peripheral has COUNT or MASK macro in device.h."""
    findings: list[tuple[str, str]] = []
    if not device_h.is_file():
        return findings

    text = device_h.read_text(encoding="utf-8", errors="replace")
    for short, info in sorted(declarations.items()):
        if info["count"] == 0:
            continue
        if short not in files and short not in _REGISTRY:
            continue
        upper = info["upper"]

        if upper == "GPIO":
            has_port_mask = re.search(r"^\s*#\s*define\s+VSF_HW_GPIO_PORT_MASK\b", text, re.MULTILINE)
            has_port_count = re.search(r"^\s*#\s*define\s+VSF_HW_GPIO_PORT_COUNT\b", text, re.MULTILINE)
            if not has_port_mask and not has_port_count:
                findings.append((
                    short,
                    "VSF_HW_GPIO_PORT_COUNT declared but neither VSF_HW_GPIO_PORT_MASK nor VSF_HW_GPIO_PORT_COUNT found",
                ))
            continue

        has_mask = re.search(rf"^\s*#\s*define\s+VSF_HW_{re.escape(upper)}_MASK\b", text, re.MULTILINE)
        has_count = re.search(rf"^\s*#\s*define\s+VSF_HW_{re.escape(upper)}_COUNT\b", text, re.MULTILINE)
        if not has_mask and not has_count:
            findings.append((
                short,
                f"VSF_HW_{upper}_COUNT={info['count']} but neither VSF_HW_{upper}_MASK nor VSF_HW_{upper}_COUNT found",
            ))
    return findings


def check_host_sim_no_reimplement(periph_dirs: Path | list[Path]) -> list[tuple[Path, str]]:
    """In host_sim track, verify no header enables VSF_*_CFG_REIMPLEMENT_TYPE_*."""
    dirs = [periph_dirs] if isinstance(periph_dirs, Path) else periph_dirs
    findings: list[tuple[Path, str]] = []
    reimpl_re = re.compile(
        r"^\s*#\s*define\s+(VSF_[A-Z0-9_]+_CFG_REIMPLEMENT_TYPE_[A-Z0-9_]+)\s+ENABLED\b",
        re.MULTILINE,
    )
    for scan_dir in dirs:
        if not scan_dir.exists():
            continue
        for hfile in scan_dir.rglob("*.h"):
            text = hfile.read_text(encoding="utf-8", errors="replace")
            for m in reimpl_re.finditer(text):
                findings.append((hfile, m.group(1)))
    return findings


def _resolve_scan_dir(chip_dir: Path) -> tuple[list[Path], Path, Path]:
    """Resolve (scan_dirs, device_h, driver_h) supporting chip/ and series common/ layouts."""
    device_h = chip_dir / "device.h"
    driver_h = chip_dir / "driver.h"
    shared_common = chip_dir.parent / "common"
    if device_h.is_file():
        dirs = [chip_dir]
        if shared_common.is_dir() and shared_common != chip_dir:
            dirs.append(shared_common)
        return dirs, device_h, driver_h
    common_dir = chip_dir / "common"
    if (common_dir / "device.h").is_file():
        return [common_dir], common_dir / "device.h", common_dir / "driver.h"
    # Variant fallback (e.g. AT32F43X/AT32F435/device.h)
    for child in sorted(chip_dir.iterdir()):
        if child.is_dir() and (child / "device.h").is_file():
            if common_dir.is_dir():
                return [common_dir, child], child / "device.h", child / "driver.h"
            return [child], child / "device.h", child / "driver.h"
    return [chip_dir], device_h, driver_h


def audit(
    chip: str,
    driver_dir: Path,
    board_dir: Path | None,
    cfg_path: Path | None,
    arch_type: str = "auto",
) -> int:
    parts = Path(chip).parts
    if len(parts) < 2:
        print("Error: --chip must be Vendor/Chip (or Vendor/Series)", file=sys.stderr)
        return 3

    chip_dir = driver_dir.joinpath(*parts)
    if not chip_dir.exists():
        print(f"Error: chip directory not found: {chip_dir}", file=sys.stderr)
        return 3

    scan_dirs, device_h, driver_h = _resolve_scan_dir(chip_dir)
    if not device_h.is_file():
        print(f"Error: device.h not found under {chip_dir}", file=sys.stderr)
        return 3

    device_text = device_h.read_text(encoding="utf-8", errors="replace")
    resolved_arch = detect_arch_type(device_h, device_text) if arch_type == "auto" else arch_type

    errors = 0
    warnings = 0

    files = scan_peripheral_files(scan_dirs)
    declarations = scan_device_h(device_h, files)
    periph_irqns = scan_device_h_irqn_values(device_h, files)
    template_blocks = scan_driver_h(driver_h) if driver_h.is_file() else set()
    enabled = set()
    if cfg_path and cfg_path.is_file():
        enabled = scan_vsf_usr_cfg(cfg_path)

    dirs_desc = ", ".join(str(d) for d in scan_dirs)
    print(f"=== Auditing {chip} (arch={resolved_arch}, dir={dirs_desc}) ===\n")

    # 1. Declaration gaps: declared in device.h but no files (ignore non-peripheral macros like RAM/WWDT)
    for short, info in sorted(declarations.items()):
        if short not in _REGISTRY:
            continue
        if info["count"] > 0 and short not in files:
            print(f"[declaration-gap] {short}: VSF_HW_{info['upper']}_COUNT={info['count']} but no {short}/ directory")
            errors += 1

    # 2. Enable gaps: declared but not enabled
    if cfg_path and cfg_path.is_file():
        for short, info in sorted(declarations.items()):
            if short not in _REGISTRY or _is_usb_stack_guard(short):
                continue
            if info["count"] > 0:
                mapped = _macro_suffix(short)
                cfg_text = cfg_path.read_text(encoding="utf-8", errors="replace")
                cfg_enabled = bool(
                    re.search(rf"^\s*#\s*define\s+VSF_HAL_USE_{mapped}\s+ENABLED", cfg_text, re.MULTILINE)
                )
                if not cfg_enabled:
                    print(f"[enable-gap] {short}: declared in device.h but VSF_HAL_USE_{mapped} not ENABLED in {cfg_path}")
                    warnings += 1

    # 3. Template block gaps: enabled but no template block in driver.h
    if driver_h.is_file() and cfg_path and cfg_path.is_file():
        for short in sorted(enabled):
            if short not in template_blocks and short in files:
                print(f"[template-block-gap] {short}: enabled in vsf_usr_cfg.h but no template block in driver.h")
                errors += 1

    # 4. Stale declarations: files exist with COUNT=0 or missing declaration
    for short in sorted(files):
        if short in declarations and declarations[short]["count"] == 0:
            print(f"[stale-declaration] {short}: files exist but VSF_HW_{declarations[short]['upper']}_COUNT=0")
            warnings += 1
        elif short not in declarations:
            print(f"[stale-declaration] {short}: files exist but no VSF_HW_* declaration in device.h")
            warnings += 1

    # 5. Init wiring (soft warning)
    for short, msg in check_init_wiring(scan_dirs, declarations, board_dir):
        print(f"[init-wiring] {short}: {msg}")
        warnings += 1

    # 6. Include convention (baremetal only)
    for cfile, inc in check_include_convention(scan_dirs, arch_type=resolved_arch):
        print(f"[include-convention] {cfile}: {inc} — use hal/driver/vendor_driver.h instead")
        warnings += 1

    # 7 & 9. Baremetal-only NVIC / MASK checks
    if resolved_arch == "baremetal":
        for short, msg in check_irqn_usage(scan_dirs, periph_irqns):
            print(f"[hardcoded-irq] {short}: {msg}")
            errors += 1

        for short, msg in check_device_h_mask(device_h, declarations, files):
            print(f"[missing-mask] {short}: {msg}")
            errors += 1
    else:
        print(f"[info] {resolved_arch} track: skipped baremetal NVIC/MASK checks")

    # 8. driver.h include order
    for short, msg in check_driver_h_includes(driver_h, files):
        print(f"[driver-h-include] {short}: {msg}")
        errors += 1

    # 10. host_sim: forbid REIMPLEMENT_TYPE_*
    if resolved_arch == "host_sim":
        for hfile, macro in check_host_sim_no_reimplement(scan_dirs):
            print(f"[host-sim-reimplement-type] {hfile}: {macro} == ENABLED forbidden in host_sim")
            errors += 1

    print()
    if errors:
        print(f"FAIL: {errors} error(s), {warnings} warning(s)")
        return 1
    elif warnings:
        print(f"PASS: {warnings} warning(s)")
        return 2
    else:
        print("PASS: all checks passed")
        return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Cross-file port completeness auditor (multi-track aware).")
    parser.add_argument("--chip", required=True, help="Chip path, e.g. RaspberryPi/RP2040 or Artery/AT32F402_405")
    parser.add_argument("--driver-dir", default="source/hal/driver", help="Path to driver directory")
    parser.add_argument("--board-dir", help="Path to board directory (e.g. board/pico)")
    parser.add_argument("--vsf-usr-cfg", help="Path to vsf_usr_cfg.h (default: auto-discover from board-dir)")
    parser.add_argument(
        "--arch-type",
        choices=(*ARCH_TYPES, "auto"),
        default="auto",
        help="Architecture track (baremetal, rtos_hosted, host_sim, auto). Default: auto.",
    )
    args = parser.parse_args()

    driver_dir = Path(args.driver_dir).resolve()

    cfg_path: Path | None = None
    if args.vsf_usr_cfg:
        cfg_path = Path(args.vsf_usr_cfg).resolve()
    elif args.board_dir:
        board_cfg = Path(args.board_dir) / "vsf_usr_cfg.h"
        if board_cfg.is_file():
            cfg_path = board_cfg.resolve()

    return audit(
        args.chip,
        driver_dir,
        Path(args.board_dir) if args.board_dir else None,
        cfg_path,
        arch_type=args.arch_type,
    )


if __name__ == "__main__":
    sys.exit(main())

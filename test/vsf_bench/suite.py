"""Suite discovery, script loading, and resolution.

Pure functions — no hardware interaction. Testable without a board.
"""

import importlib.util
import sys
from pathlib import Path


def discover_suites() -> dict[str, Path]:
    """Walk the test tree and return {suite_name: script_path}.

    Discovers `vsf_test_<suite>.py` files under `vsf/test/module/hal/`.
    Uses the script's own location (vsf/test/vsf_bench/) to find the
    sibling `module/hal/` directory, so discovery works regardless of
    project layout (root repo, vsf.demo directly, or a private HAL).
    """
    suites: dict[str, Path] = {}
    # vsf_bench and module are siblings under vsf/test/.
    base = (Path(__file__).resolve().parent / ".." / "module").resolve()
    if not base.exists():
        return suites

    def _scan_dir(scan_dir: Path) -> None:
        if not scan_dir.is_dir():
            return
        dirs = [scan_dir, *(e for e in scan_dir.iterdir() if e.is_dir())]
        for d in dirs:
            for f in d.glob("vsf_test_*.py"):
                suites[f.stem.removeprefix("vsf_test_")] = f

    # Scan HAL driver and arch sub-trees
    _scan_dir(base / "hal" / "driver")
    _scan_dir(base / "hal" / "arch")
    return suites


def load_script_module(path: Path):
    """Import a test script `.py` file as a module."""
    if not path.exists():
        raise FileNotFoundError(f"Test script not found: {path}")
    spec = importlib.util.spec_from_file_location("test_script", path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Cannot create module spec for {path}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    if not hasattr(mod, "run"):
        raise AttributeError(f"Test script {path} must define run(serial)")
    return mod


def script_needs_la(script_path: Path | None, mod=None) -> bool:
    """A script needs LA iff it defines `decode()`."""
    if mod is not None:
        return hasattr(mod, "decode")
    if script_path is None:
        return False
    try:
        source = script_path.read_text()
        return "def decode(" in source
    except Exception:
        return False


def resolve_suites(
    requested: list[str] | None,
    script_override: Path | None,
    discovered: dict[str, Path],
) -> list[tuple[str, Path | None]]:
    """Apply --suite / --script arguments to the discovered suite map.

    * No --suite → run every discovered suite in alphabetical order.
    * One or more --suite names → run those, in given order.
    * --script overrides the script path for a single --suite.
    """
    if requested:
        if script_override and len(requested) > 1:
            raise ValueError("--script can only be used with a single --suite")
        ordered: list[tuple[str, Path | None]] = []
        for name in requested:
            if script_override:
                ordered.append((name, script_override.resolve()))
            elif name in discovered:
                ordered.append((name, discovered[name]))
            else:
                raise KeyError(
                    f"Suite not found: {name}. Discovered: {sorted(discovered.keys())}"
                )
        return ordered
    return [(name, discovered[name]) for name in sorted(discovered.keys())]

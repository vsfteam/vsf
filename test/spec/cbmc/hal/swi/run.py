"""Run bounded CBMC proof for VSF HAL ARM SWI template with mid-write preemption hook."""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
VSF_ROOT = HERE.parents[4]
VSF_SRC = VSF_ROOT / "source"
CFG_DIR = VSF_ROOT / "test/spec/cbmc/cfg/hal"
SCRIPTS_DIR = VSF_ROOT / "test/spec/scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402

_HANDLER_WRITE_RE = re.compile(
    r"(__mcu_common\.swi\[idx\]\.handler\s*=\s*handler\s*;)"
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    parser.add_argument("--unwind", type=int, default=2)
    args = parser.parse_args()

    cpp = [
        args.compiler, "-E", "-std=gnu11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{CFG_DIR}", f"-I{VSF_SRC}", "-fms-extensions",
        "-DVSF_CBMC_USE_SWI_TEMPLATE=1",
    ]
    src = HERE / "vsf_hal_swi_template_cbmc.c"

    with tempfile.TemporaryDirectory(prefix="vsf-cbmc-swi-") as tmp:
        tmp_dir = Path(tmp)
        pp_out = tmp_dir / "0_vsf_hal_swi_template_cbmc.i"
        pp = subprocess.run([*cpp, str(src), "-o", str(pp_out)], cwd=VSF_ROOT, capture_output=True, text=True)
        if pp.returncode != 0:
            print(pp.stderr or pp.stdout, file=sys.stderr)
            return pp.returncode

        text = lower_plooc_ms_anon(pp_out.read_text(encoding="utf-8", errors="replace"))
        hooked, count = _HANDLER_WRITE_RE.subn(
            r"\1 __vsf_cbmc_swi_preempt_hook();", text, count=1
        )
        if count != 1:
            print(f"Expected 1 handler assignment in __vsf_drv_swi_init, found {count}", file=sys.stderr)
            return 2
        pp_out.write_text(hooked, encoding="utf-8")

        cmd = [
            args.cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
            "--unwind", str(args.unwind),
            "--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical",
            str(pp_out),
        ]
        res = subprocess.run(cmd, cwd=tmp_dir, capture_output=True, text=True, errors="replace")
        if res.returncode != 0:
            tail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-25:])
            print(tail, file=sys.stderr)
        return res.returncode


if __name__ == "__main__":
    raise SystemExit(main())

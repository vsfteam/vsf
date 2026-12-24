"""Run bounded CBMC proofs for VSF service/fifo (small, 8B/16B aligned, depth bounds)."""

from __future__ import annotations

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
VSF_ROOT = HERE.parents[4]
VSF_SRC = VSF_ROOT / "source"
CFG_DIR = VSF_ROOT / "test/spec/cbmc/cfg/core_ext"
SCRIPTS_DIR = VSF_ROOT / "test/spec/scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402

FUNCTIONS = (
    "verify_small_fifo",
    "verify_aligned8_fifo",
    "verify_aligned16_fifo",
    "verify_depth_bounds",
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    parser.add_argument("--unwind", type=int, default=5)
    args = parser.parse_args()

    cpp = [
        args.compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{CFG_DIR}", f"-I{VSF_SRC}", "-fms-extensions",
        "-DVSF_CBMC_USE_FIFO_ASSERT_HOOK=1",
    ]
    sources = (
        HERE / "vsf_fifo_cbmc.c",
        VSF_SRC / "service/fifo/vsf_fifo.c",
    )

    with tempfile.TemporaryDirectory(prefix="vsf-cbmc-fifo-") as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for idx, src in enumerate(sources):
            out = tmp_dir / f"{idx}_{src.with_suffix('.i').name}"
            pp = subprocess.run([*cpp, str(src), "-o", str(out)], cwd=VSF_ROOT, capture_output=True, text=True)
            if pp.returncode != 0:
                print(pp.stderr or pp.stdout, file=sys.stderr)
                return pp.returncode
            out.write_text(lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            inputs.append(str(out))

        for fn in FUNCTIONS:
            cmd = [
                args.cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
                "--function", fn, "--unwind", str(args.unwind),
                "--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical",
                *inputs,
            ]
            res = subprocess.run(cmd, cwd=tmp_dir, capture_output=True, text=True, errors="replace")
            if res.returncode != 0:
                tail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-25:])
                print(f"[{fn}] FAIL({res.returncode})\n{tail}", file=sys.stderr)
                return res.returncode
            print(f"[{fn}] PASS", flush=True)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

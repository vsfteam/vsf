"""Run bounded CBMC proof for VSF heap bounds, calloc overflow, and strdup OOM."""
# @cbmc-json {"name": "vsf_heap_bounds", "group": "service", "unwind": 10, "is_script": true}

import argparse
from pathlib import Path
import sys
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
VSF_ROOT = HERE.parents[4]
VSF_SRC = VSF_ROOT / "source"
SCRIPTS_DIR = VSF_ROOT / "test/spec/scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    parser.add_argument("--unwind", type=int, default=10)
    args = parser.parse_args()

    cfg_dir = VSF_ROOT / "test/spec/cbmc/service/heap_bounds"
    cpp = [
        args.compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{cfg_dir}", f"-I{VSF_SRC}", "-fms-extensions", "-std=gnu11",
    ]
    sources = (
        HERE / "bounds.c",
        VSF_SRC / "service/heap/vsf_heap.c",
    )

    with tempfile.TemporaryDirectory(prefix="vsf-cbmc-heap-bounds-") as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for idx, src in enumerate(sources):
            out = tmp_dir / f"{idx}_{src.with_suffix('.i').name}"
            subprocess.run([*cpp, str(src), "-o", str(out)], cwd=VSF_ROOT, check=True)
            out.write_text(lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            inputs.append(str(out))

        cmd = [
            args.cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
            "--unwind", str(args.unwind), "--unwinding-assertions",
            "--undefined-shift-check", "--slice-formula", "--sat-solver", "cadical",
            *inputs,
        ]
        res = subprocess.run(cmd, cwd=tmp_dir)
        return res.returncode


if __name__ == "__main__":
    raise SystemExit(main())

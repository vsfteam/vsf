"""Run bounded CBMC proof for VSF heap size-class mapping."""
# @cbmc name=service_heap_classes group=service unwind=23 is_script=true

import argparse
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
VSF_ROOT = HERE.parents[4]
VSF_SRC = VSF_ROOT / "source"
HEAP_ARCH = VSF_SRC / "hal/arch/vsf_arch_abstraction.c"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    parser.add_argument("--mode", choices=("proof", "cover"), default="proof")
    parser.add_argument("--unwind", type=int, default=23)
    args = parser.parse_args()

    flags = [f"-I{HERE}", f"-I{VSF_SRC}", "-fms-extensions"]
    cpp = [args.compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb", *flags]
    if args.mode == "cover":
        cpp.append("-DVSF_CBMC_COVER")

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for src in (HERE / "classes.c", HEAP_ARCH):
            out = tmp_dir / src.with_suffix(".i").name
            subprocess.run([*cpp, str(src), "-o", str(out)], cwd=VSF_ROOT, check=True)
            inputs.append(str(out))
        cmd = [args.cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11", "--unwind", str(args.unwind)]
        if args.mode == "proof":
            cmd += ["--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical"]
        else:
            cmd += ["--cover", "cover"]
        res = subprocess.run([*cmd, *inputs], cwd=tmp_dir)
        return res.returncode


if __name__ == "__main__":
    raise SystemExit(main())

"""Run bounded CBMC proofs for VSF kernel eda_queue (base + ISR rollback)."""
# @cbmc-json {"name": "vsf_eda_queue_isr", "group": "kernel", "unwind": 5, "is_script": true}

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
VSF_ROOT = HERE.parents[4]
VSF_SRC = VSF_ROOT / "source"
CFG_DIR = VSF_ROOT / "test/spec/cbmc/cfg/edge"
SCRIPTS_DIR = VSF_ROOT / "test/spec/scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402


def _run_variant(
    name: str,
    extra_flags: tuple[str, ...],
    unwind: int,
    compiler: str,
    cbmc: str,
) -> tuple[str, int, str]:
    cpp = [
        compiler, "-E", "-std=gnu11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{CFG_DIR}", f"-I{VSF_SRC}", "-fms-extensions",
        "-DVSF_CBMC_USE_EDA_QUEUE=1", *extra_flags,
    ]
    sources = (
        HERE / "eda_queue_isr.c",
        VSF_SRC / "kernel/vsf_eda.c",
        VSF_SRC / "kernel/vsf_evtq_array.c",
        VSF_SRC / "utilities/template/vsf_list.c",
    )
    with tempfile.TemporaryDirectory(prefix=f"vsf-cbmc-{name}-") as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for idx, src in enumerate(sources):
            out = tmp_dir / f"{idx}_{src.with_suffix('.i').name}"
            pp = subprocess.run([*cpp, str(src), "-o", str(out)], cwd=VSF_ROOT, capture_output=True, text=True)
            if pp.returncode != 0:
                return name, pp.returncode, (pp.stderr or pp.stdout).strip()
            out.write_text(lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            inputs.append(str(out))

        cmd = [
            cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
            "--unwind", str(unwind),
            "--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical",
            *inputs,
        ]
        res = subprocess.run(cmd, cwd=tmp_dir, capture_output=True, text=True, errors="replace")
        if res.returncode != 0:
            tail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-25:])
            return name, res.returncode, tail
    return name, 0, ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    parser.add_argument("--unwind", type=int, default=6)
    args = parser.parse_args()

    variants = (
        ("vsf_eda_queue_base", (), args.unwind),
        (
            "vsf_eda_queue_isr",
            ("-DVSF_SYNC_CFG_SUPPORT_ISR=ENABLED", "-DVSF_EDA_QUEUE_CFG_SUPPORT_ISR=ENABLED", "-DVSF_CBMC_QUEUE_ISR_ONLY=1"),
            5,
        ),
    )

    with ThreadPoolExecutor(max_workers=len(variants)) as pool:
        futs = [pool.submit(_run_variant, n, fl, u, args.compiler, args.cbmc) for n, fl, u in variants]
        for fut in as_completed(futs):
            name, rc, detail = fut.result()
            if rc != 0:
                print(f"[{name}] FAIL({rc})\n{detail}", file=sys.stderr)
                return rc
            print(f"[{name}] PASS", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

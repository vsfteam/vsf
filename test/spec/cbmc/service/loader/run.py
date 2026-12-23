"""Run bounded CBMC proofs for VSF service/loader/elf/vsf_elfloader.c."""
# @cbmc-json {"name": "vsf_elfloader", "group": "service", "unwind": 9, "is_script": true}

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
SCRIPTS_DIR = HERE.parents[2] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402

CASES = (
    (0, "strcmp.0:5,__vsf_elfloader_load_cb.0:8,vsf_elfloader_load.0:3,vsf_elfloader_load.1:1,vsf_elfloader_load.2:1,vsf_elfloader_load.3:1,vsf_elfloader_foreach_program_header.0:3,vsf_elfloader_foreach_section.0:2,__vsf_elfloader_rel_rela.0:1"),
    (1, "strcmp.0:5,__vsf_elfloader_load_cb.0:4,vsf_elfloader_load.0:3,vsf_elfloader_load.1:1,vsf_elfloader_load.2:1,vsf_elfloader_load.3:1,vsf_elfloader_foreach_program_header.0:3,vsf_elfloader_foreach_section.0:2,__vsf_elfloader_rel_rela.0:1"),
    (2, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:1,vsf_elfloader_load.2:1,vsf_elfloader_load.3:1,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:3,__vsf_elfloader_rel_rela.0:1"),
    (3, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:1,vsf_elfloader_load.2:1,vsf_elfloader_load.3:1,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:4,__vsf_elfloader_rel_rela.0:1"),
    (4, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:1,vsf_elfloader_load.2:1,vsf_elfloader_load.3:1,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:4,__vsf_elfloader_rel_rela.0:1"),
    (5, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:2,vsf_elfloader_load.2:5,vsf_elfloader_load.3:3,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:5,__vsf_elfloader_rel_rela.0:1"),
    (6, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:2,vsf_elfloader_load.2:5,vsf_elfloader_load.3:3,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:5,__vsf_elfloader_rel_rela.0:1"),
    (7, "strcmp.0:9,__vsf_elfloader_load_cb.0:1,vsf_elfloader_load.0:3,vsf_elfloader_load.1:2,vsf_elfloader_load.2:5,vsf_elfloader_load.3:3,vsf_elfloader_foreach_program_header.0:2,vsf_elfloader_foreach_section.0:5,__vsf_elfloader_rel_rela.0:1"),
)


def _run_case(case_id: int, uw: str, compiler: str, cbmc: str) -> tuple[int, int, str]:
    cpp = [
        compiler, "-E", "-std=gnu11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{HERE}", f"-I{VSF_SRC}", "-fms-extensions",
        f"-DVSF_CBMC_ELF_CASE={case_id}",
    ]
    srcs = (HERE / "elfloader.c", VSF_SRC / "service/loader/elf/vsf_elfloader.c")
    with tempfile.TemporaryDirectory(prefix=f"vsf-cbmc-elf-{case_id}-") as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for idx, src in enumerate(srcs):
            out = tmp_dir / f"{idx}_{src.with_suffix('.i').name}"
            subprocess.run([*cpp, str(src), "-o", str(out)], cwd=VSF_ROOT, check=True)
            out.write_text(lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            inputs.append(str(out))
        cmd = [
            cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
            "--object-bits", "10", "--unwind", "5", "--unwindset", uw,
            "--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical",
            *inputs,
        ]
        res = subprocess.run(cmd, cwd=tmp_dir, capture_output=True, text=True, errors="replace")
        tail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-15:])
        return case_id, res.returncode, tail


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    args = parser.parse_args()

    with ThreadPoolExecutor(max_workers=len(CASES)) as pool:
        futs = [pool.submit(_run_case, cid, uw, args.compiler, args.cbmc) for cid, uw in CASES]
        for fut in as_completed(futs):
            cid, rc, tail = fut.result()
            if rc != 0:
                print(f"vsf_elfloader case {cid} failed (rc={rc}):\n{tail}", file=sys.stderr)
                return rc
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

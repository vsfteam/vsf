#!/usr/bin/env python3
"""Build (if needed) and run the ARM9 VersatilePB QEMU PL181 SDIO HAL test."""

from __future__ import annotations

import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile


def build_sd_image(path: pathlib.Path, size_mb: int = 16) -> None:
    data = bytearray(size_mb * 1024 * 1024)
    # Sector 0: magic "0FSV" (little-endian 0x56534630) + deterministic pattern
    data[0:4] = (0x56534630).to_bytes(4, "little")
    for i in range(4, 512):
        data[i] = (0xA0 + i) & 0xFF
    # Sector 1: magic "1FSV" (little-endian 0x56534631) + deterministic pattern
    data[512:516] = (0x56534631).to_bytes(4, "little")
    for i in range(4, 512):
        data[512 + i] = (0xB1 + i) & 0xFF
    path.write_bytes(data)


def find_ninja() -> str | None:
    exe_names = ("ninja.exe", "ninja") if os.name == "nt" else ("ninja",)
    candidates: list[str] = []
    for entry in os.environ.get("PATH", "").split(os.pathsep):
        if not entry:
            continue
        for name in exe_names:
            p = pathlib.Path(entry) / name
            if p.is_file():
                candidates.append(str(p))
    for cand in candidates:
        if "iar" not in cand.lower():
            return cand
    return candidates[0] if candidates else None


def ensure_elf(source_dir: pathlib.Path, build_dir: pathlib.Path) -> pathlib.Path:
    cmake = shutil.which("cmake")
    if not cmake:
        raise RuntimeError("cmake not found on PATH")
    cfg_cmd = [cmake, "-S", str(source_dir), "-B", str(build_dir)]
    ninja = find_ninja()
    if ninja:
        cfg_cmd.extend(["-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={ninja}"])
    subprocess.run(cfg_cmd, check=True)
    subprocess.run([cmake, "--build", str(build_dir)], check=True)
    elf = build_dir / "arm_versatilepb_sdio.elf"
    if not elf.is_file():
        raise FileNotFoundError(f"built ELF not found: {elf}")
    return elf


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", type=pathlib.Path, default=None)
    parser.add_argument("--qemu", default=shutil.which("qemu-system-arm") or "qemu-system-arm")
    parser.add_argument("--timeout", type=int, default=15)
    args = parser.parse_args()

    here = pathlib.Path(__file__).resolve().parent
    if not shutil.which(args.qemu) and not pathlib.Path(args.qemu).exists():
        print(f"ERROR: qemu-system-arm not found: {args.qemu}", file=sys.stderr)
        return 2

    with tempfile.TemporaryDirectory(prefix="vsf_versatilepb_sdio_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        elf = args.elf
        if elf is None:
            elf = ensure_elf(here, tmp_dir / "build")
        sd_img = tmp_dir / "sd.img"
        build_sd_image(sd_img)

        cmd_qemu = [
            args.qemu,
            "-M", "versatilepb",
            "-nographic",
            "-semihosting",
            "-kernel", str(elf),
            "-drive", f"if=sd,format=raw,file={sd_img}",
        ]
        res = subprocess.run(cmd_qemu, capture_output=True, text=True, timeout=args.timeout)
        print(res.stdout, end="")
        if res.stderr:
            print(res.stderr, file=sys.stderr, end="")
        if res.returncode != 0:
            return res.returncode
        if "[PASS] ALL VERSATILEPB QEMU HAL TESTS PASSED" not in res.stdout:
            print("ERROR: missing PASS marker in QEMU output", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

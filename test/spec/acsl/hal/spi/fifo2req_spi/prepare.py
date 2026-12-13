"""Generate annotated, preprocessed VSF C and build native SPI witnesses on Linux."""
import argparse
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
SPI = Path("source/hal/driver/common/spi")
TEST = Path("test/module/hal/common_regression")
BEFORE = "33bdd766ad3d335228701a2046da4997eaa1cd7b"


def insert_once(text, anchor, prefix):
    if text.count(anchor) != 1:
        raise ValueError(f"Expected one occurrence of {anchor}")
    return text.replace(anchor, prefix + anchor)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vsf", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    repo = args.vsf.resolve()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    flags = ["gcc", "-std=gnu11", "-fms-extensions", "-ffunction-sections", "-fdata-sections",
             "-Wno-incompatible-pointer-types", '-DVSF_DRIVER_HEADER="common_reg_driver.h"',
             "-D__CPU_X64__", "-D__LINUX__", "-I", str(TEST), "-Isource", "-I", str(SPI)]
    source = repo / SPI / "fifo2req_spi.c"
    current = source.read_text()
    drop = "memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));"
    start = current.index("vsf_err_t vsf_fifo2req_spi_cancel_transfer(")
    end = current.index("\n}", start)
    body = current[start:end]
    if body.count(drop) != 1:
        raise ValueError("Expected exactly one RX reset inside cancel_transfer")
    mutant = out / "omit_rx_reset.c"
    mutant.write_text(current[:start] + body.replace(drop, "") + current[end:])
    for label, cfile in (("current", source), ("omit_rx_reset", mutant)):
        pp = subprocess.check_output([*flags, "-E", "-P", str(cfile)], cwd=repo, text=True)
        cancel = "vsf_err_t vsf_fifo2req_spi_cancel_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr)"
        getter = "void vsf_fifo2req_spi_get_transferred_count(vsf_fifo2req_spi_t *fifo2req_spi_ptr,"
        pp = pp[:pp.index("\n}", pp.index(getter)) + 2] + "\n"
        pp = insert_once(pp, cancel, (HERE / "platform.acsl").read_text() + (HERE / "cancel.acsl").read_text())
        pp = insert_once(pp, getter, (HERE / "get_count.acsl").read_text())
        (out / f"{label}.i").write_text(pp)
    old = out / "before.c"
    old.write_bytes(subprocess.check_output(["git", "show", f"{BEFORE}:{SPI.as_posix()}/fifo2req_spi.c"], cwd=repo))
    for label, cfile, test in (("before", old, repo / TEST / "test_fifo2req_spi.c"),
                               ("current", source, repo / TEST / "test_fifo2req_spi.c"),
                               ("omit_rx_reset", mutant, repo / TEST / "test_fifo2req_spi.c"),
                               ("payload", source, HERE / "witness.c")):
        subprocess.run([*flags, "-Wl,--gc-sections", str(test), str(cfile),
                        str(TEST / "common_reg_arch.c"), str(SPI / "spi_common.c"),
                        "-o", str(out / label)], cwd=repo, check=True)


if __name__ == "__main__":
    main()

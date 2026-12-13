"""Check SPI cancel/count contracts in one prepared VSF translation unit."""
import argparse
import json
from pathlib import Path
import subprocess

CANCEL = "vsf_fifo2req_spi_cancel_transfer"
GET = "vsf_fifo2req_spi_get_transferred_count"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unit", type=Path)
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    result = args.result.resolve()
    result.parent.mkdir(parents=True, exist_ok=True)
    cmd = ["frama-c", "-machdep", "gcc_x86_64", "-kernel-warn-key", "CERT:MSC:38=feedback",
           "-instantiate", "-instantiate-fct", CANCEL,
           "-wp", "-wp-rte", "-wp-model", "Bytes", "-wp-fct", f"{CANCEL},{GET}",
           "-wp-prover", "qed,alt-ergo,z3", "-wp-timeout", "20", "-wp-report-json", str(result),
           str(args.unit)]
    subprocess.run(cmd, check=True)
    goals = json.loads(result.read_text())
    properties = {g["property"] for g in goals}
    for function, names in ((CANCEL, ("success", "rx_released", "tx_released", "rx_progress",
                                      "tx_progress", "fifo_irqs_disabled", "irq_level_restored")),
                            (GET, ("tx_readback", "rx_readback", "irq_level_restored"))):
        for name in names:
            if f"{function}_ensures_{name}" not in properties:
                raise RuntimeError(f"Missing proof obligation: {function} {name}")
    pending = [g for g in goals if g["verdict"] != "valid"]
    for goal in pending:
        print(goal["goal"], goal["verdict"])
    print(f"{len(goals) - len(pending)}/{len(goals)} valid")
    return int(bool(pending))


if __name__ == "__main__":
    raise SystemExit(main())

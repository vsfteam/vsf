#!/usr/bin/env python3
"""
Lightweight C Source-Level Mutation Testing Runner for VSF HAL.

Generates single-line operator/guard mutants on specified C source files,
incrementally rebuilds with Ninja, runs CTest, and reports mutation kill rate.
Always restores original source files before exiting.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time


MUTATION_RULES = [
    ("eq_to_ne", re.compile(r" == "), " != "),
    ("ne_to_eq", re.compile(r" != "), " == "),
    ("and_to_or", re.compile(r" && "), " || "),
    ("or_to_and", re.compile(r" \|\| "), " && "),
    ("lt_to_le", re.compile(r" < "), " <= "),
    ("le_to_lt", re.compile(r" <= "), " < "),
    ("gt_to_ge", re.compile(r" > "), " >= "),
    ("ge_to_gt", re.compile(r" >= "), " > "),
    ("true_to_false", re.compile(r"\btrue\b"), "false"),
    ("false_to_true", re.compile(r"\bfalse\b"), "true"),
]


def discover_mutants(file_path, max_per_file):
    with open(file_path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()

    mutants = []
    in_block_comment = False
    for idx, line in enumerate(lines):
        stripped = line.strip()
        if "/*" in stripped and "*/" not in stripped:
            in_block_comment = True
            continue
        if in_block_comment:
            if "*/" in stripped:
                in_block_comment = False
            continue
        if not stripped or stripped.startswith("//") or stripped.startswith("#") or stripped.startswith("*"):
            continue
        if "VSF_HAL_ASSERT" in stripped or "VSF_ASSERT" in stripped:
            continue

        for rule_name, pat, repl in MUTATION_RULES:
            if pat.search(line):
                mutated = pat.sub(repl, line, count=1)
                if mutated != line:
                    mutants.append((idx, rule_name, line.rstrip(), mutated.rstrip()))
                    break
        if max_per_file > 0 and len(mutants) >= max_per_file:
            break
    return lines, mutants


def run_build_and_test(build_dir, test_regex, test_label, test_exclude_label, jobs, timeout):
    rb = subprocess.run(["cmake", "--build", build_dir, "-j", str(jobs)],
                        text=True, capture_output=True)
    if rb.returncode != 0:
        return "COMPILE_ERR"
    cmd = ["ctest", "--test-dir", build_dir, "--output-on-failure", "--timeout", "10", "-j", str(jobs)]
    if test_regex:
        cmd += ["-R", test_regex]
    if test_label:
        cmd += ["-L", test_label]
    if test_exclude_label:
        cmd += ["-LE", test_exclude_label]
    try:
        rt = subprocess.run(cmd, text=True, capture_output=True, timeout=timeout)
        return "SURVIVED" if rt.returncode == 0 else "KILLED"
    except subprocess.TimeoutExpired:
        return "KILLED"


def main():
    ap = argparse.ArgumentParser(description="Run C source mutation testing against CTest.")
    ap.add_argument("--build-dir", required=True, help="Configured CMake/Ninja build directory")
    ap.add_argument("--files", nargs="+", required=True, help="C source files to mutate")
    ap.add_argument("--test-regex", default="", help="Optional CTest -R regex filter")
    ap.add_argument("--test-label", default="", help="Optional CTest -L label filter")
    ap.add_argument("--test-exclude-label", default="", help="Optional CTest -LE exclude-label filter")
    ap.add_argument("--max-per-file", type=int, default=25, help="Max mutants per file (0=all)")
    ap.add_argument("--jobs", type=int, default=4, help="Parallel build/test jobs")
    ap.add_argument("--summary-out", default=os.environ.get("GITHUB_STEP_SUMMARY", ""),
                    help="Optional Markdown summary output path")
    ap.add_argument("--badge-json", default="", help="Optional Shields.io badge JSON output path")
    args = ap.parse_args()

    # Baseline check
    base = run_build_and_test(args.build_dir, args.test_regex, args.test_label,
                              args.test_exclude_label, args.jobs, timeout=60)
    if base != "SURVIVED":
        print(f"FAIL baseline tests did not pass (status={base})", file=sys.stderr)
        return 1

    rows = []
    total_killed = 0
    total_survived = 0
    total_err = 0

    for fpath in args.files:
        orig_bytes = open(fpath, "rb").read()
        orig_lines, mutants = discover_mutants(fpath, args.max_per_file)
        killed = survived = comp_err = 0
        t0 = time.time()
        try:
            for line_idx, rule_name, orig_s, mut_s in mutants:
                mod_lines = list(orig_lines)
                mod_lines[line_idx] = mut_s + "\n"
                with open(fpath, "w", encoding="utf-8", newline="\n") as f:
                    f.writelines(mod_lines)
                res = run_build_and_test(args.build_dir, args.test_regex, args.test_label,
                                         args.test_exclude_label, args.jobs, timeout=30)
                if res == "KILLED":
                    killed += 1
                elif res == "SURVIVED":
                    survived += 1
                    print(f"  [SURVIVED] {fpath}:{line_idx + 1} ({rule_name}): {orig_s.strip()} -> {mut_s.strip()}")
                else:
                    comp_err += 1
        finally:
            with open(fpath, "wb") as f:
                f.write(orig_bytes)

        dt = time.time() - t0
        effective = killed + survived
        score = (100.0 * killed / effective) if effective > 0 else 100.0
        total_killed += killed
        total_survived += survived
        total_err += comp_err
        rows.append((fpath, killed, survived, comp_err, score, dt))
        print(f"[MUTATE] {fpath}: killed={killed} survived={survived} compile_err={comp_err} score={score:.1f}% ({dt:.1f}s)")

    eff_all = total_killed + total_survived
    overall = (100.0 * total_killed / eff_all) if eff_all > 0 else 100.0
    print(f"\n=== OVERALL MUTATION SCORE: {total_killed}/{eff_all} ({overall:.1f}%), compile_err={total_err} ===")

    if args.summary_out:
        md = [
            "## HAL C Mutation Testing Summary\n",
            "| File | Killed | Survived | Compile Err | Mutation Score | Time |\n",
            "| :--- | ---: | ---: | ---: | ---: | ---: |\n",
        ]
        for fpath, k, s, ce, sc, dt in rows:
            md.append(f"| `{fpath}` | {k} | {s} | {ce} | **{sc:.1f}%** | {dt:.1f}s |\n")
        md.append(f"| **Total** | **{total_killed}** | **{total_survived}** | **{total_err}** | **{overall:.1f}%** | |\n")
        with open(args.summary_out, "a", encoding="utf-8", newline="\n") as f:
            f.writelines(md)

    if args.badge_json:
        os.makedirs(os.path.dirname(os.path.abspath(args.badge_json)), exist_ok=True)
        color = "brightgreen" if overall >= 85.0 else ("green" if overall >= 70.0 else ("yellow" if overall >= 50.0 else "orange"))
        with open(args.badge_json, "w", encoding="utf-8", newline="\n") as f:
            json.dump({"schemaVersion": 1, "label": "mutation", "message": f"{overall:.1f}%", "color": color}, f, indent=2)
            f.write("\n")

    return 0


if __name__ == "__main__":
    sys.exit(main())

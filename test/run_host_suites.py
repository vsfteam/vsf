#!/usr/bin/env python3
"""
Repo-wide Host C Test Suite Runner for VSF.

Reads test/host_suites.json and executes registered pure-software host test suites
across modes: asan, tsan, windows, coverage, static-analysis, mutate.
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys


def run_cmd(cmd, env=None, check=True):
    print("+", " ".join(cmd), flush=True)
    r = subprocess.run(cmd, env=env)
    if check and r.returncode != 0:
        sys.exit(r.returncode)
    return r.returncode


def badge_color(pct):
    if pct >= 85.0:
        return "brightgreen"
    if pct >= 70.0:
        return "green"
    if pct >= 50.0:
        return "yellow"
    return "orange"


def write_badge_json(path, label, pct):
    if not path:
        return
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    data = {
        "schemaVersion": 1,
        "label": label,
        "message": f"{pct:.1f}%",
        "color": badge_color(pct),
    }
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2)
        f.write("\n")


def main():
    ap = argparse.ArgumentParser(description="Run VSF repo-wide host C test suites.")
    ap.add_argument("--manifest", default="test/host_suites.json")
    ap.add_argument("--mode", required=True,
                    choices=["asan", "tsan", "windows", "coverage", "static-analysis", "mutate"])
    ap.add_argument("--module", default="all", help="Filter by module name (default: all)")
    ap.add_argument("--suite", default="", help="Comma-separated suite name(s) to run (default: all)")
    ap.add_argument("--test", default="", help="Optional CTest -R regex to run specific test(s)")
    ap.add_argument("--compiler", default="clang")
    ap.add_argument("--build-root", default="build/host_ci")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--summary-out", default="")
    ap.add_argument("--badge-json", default="")
    ap.add_argument("--max-mutants-per-file", type=int, default=20)
    args = ap.parse_args()

    with open(args.manifest, "r", encoding="utf-8") as f:
        cfg = json.load(f)

    suites = cfg.get("suites", [])
    if args.module != "all":
        suites = [s for s in suites if s.get("module") == args.module]
    if args.suite:
        wanted = {x.strip() for x in args.suite.split(",") if x.strip()}
        suites = [s for s in suites if s.get("name") in wanted]
    if args.mode == "windows":
        suites = [s for s in suites if not s.get("linux_only", False)]
    if not suites:
        print(f"No suites matched module={args.module} suite={args.suite}", file=sys.stderr)
        return 1

    if args.mode == "asan":
        for s in suites:
            bdir = os.path.join(args.build_root, f"asan_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-DVSF_HAL_TEST_SANITIZERS=ON", "-S", s["source_dir"], "-B", bdir])
            run_cmd(["cmake", "--build", bdir, "-j", str(args.jobs)])
            ct = ["ctest", "--test-dir", bdir, "--output-on-failure", "--timeout", "30", "-j", str(args.jobs)]
            if s.get("ctest_exclude_asan"):
                ct += ["-E", s["ctest_exclude_asan"]]
            if args.test:
                ct += ["-R", args.test]
            run_cmd(ct)

    elif args.mode == "windows":
        for s in suites:
            bdir = os.path.join(args.build_root, f"win_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-S", s["source_dir"], "-B", bdir])
            run_cmd(["cmake", "--build", bdir, "-j", str(args.jobs)])
            ct = ["ctest", "--test-dir", bdir, "--output-on-failure", "--timeout", "30", "-j", str(args.jobs)]
            if args.test:
                ct += ["-R", args.test]
            run_cmd(ct)

    elif args.mode == "tsan":
        for s in suites:
            targets = s.get("tsan_targets") or []
            if not targets:
                continue
            bdir = os.path.join(args.build_root, f"tsan_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-DVSF_HAL_TEST_TSAN=ON", "-S", s["source_dir"], "-B", bdir])
            run_cmd(["cmake", "--build", bdir, "--target", *targets, "-j", str(args.jobs)])
            ct = ["ctest", "--test-dir", bdir, "--output-on-failure", "--timeout", "30", "-V"]
            if s.get("tsan_regex"):
                ct += ["-R", s["tsan_regex"]]
            run_cmd(ct)

    elif args.mode == "coverage":
        cov_dir = os.path.abspath(os.path.join(args.build_root, "profraw"))
        os.makedirs(cov_dir, exist_ok=True)
        env = os.environ.copy()
        env["LLVM_PROFILE_FILE"] = os.path.join(cov_dir, "prof_%p_%m.profraw")

        objs = []
        cov_sources = []
        for s in suites:
            bdir = os.path.join(args.build_root, f"cov_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-DVSF_HAL_TEST_COVERAGE=ON", "-S", s["source_dir"], "-B", bdir])
            run_cmd(["cmake", "--build", bdir, "-j", str(args.jobs)])
            ct = ["ctest", "--test-dir", bdir, "--output-on-failure", "--timeout", "30", "-j", str(args.jobs)]
            if s.get("ctest_exclude_asan"):
                ct += ["-E", s["ctest_exclude_asan"]]
            run_cmd(ct, env=env)
            for b in sorted(glob.glob(os.path.join(bdir, s.get("coverage_bins_glob", "*")))):
                if os.path.isfile(b) and os.access(b, os.X_OK):
                    objs.append(b)
            for cs in s.get("coverage_sources", []):
                if cs not in cov_sources:
                    cov_sources.append(cs)

        profdata = os.path.join(cov_dir, "merged.profdata")
        raws = sorted(glob.glob(os.path.join(cov_dir, "*.profraw")))
        run_cmd(["llvm-profdata", "merge", "-sparse", *raws, "-o", profdata])

        cov_cmd = ["llvm-cov", "report", objs[0]]
        for ob in objs[1:]:
            cov_cmd += ["-object", ob]
        cov_cmd += [f"-instr-profile={profdata}", *cov_sources]
        r = subprocess.run(cov_cmd, text=True, capture_output=True, check=True)
        print(r.stdout)

        if args.summary_out:
            with open(args.summary_out, "a", encoding="utf-8", newline="\n") as f:
                f.write("## VSF Host C Coverage Report (llvm-cov)\n```\n")
                f.write(r.stdout)
                f.write("```\n")

        # Parse TOTAL line coverage percentage (column 10 in llvm-cov report)
        for line in reversed(r.stdout.splitlines()):
            if line.startswith("TOTAL"):
                pcts = re.findall(r"(\d+\.\d+)%", line)
                if len(pcts) >= 3:
                    line_cov = float(pcts[2])
                    write_badge_json(args.badge_json, "coverage", line_cov)
                break

    elif args.mode == "static-analysis":
        for s in suites:
            sa_srcs = s.get("static_analysis_sources") or []
            if not sa_srcs:
                continue
            bdir = os.path.join(args.build_root, f"tidy_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", "-S", s["source_dir"], "-B", bdir])

            cc = subprocess.run([
                "cppcheck", "--enable=warning,performance,portability",
                "--inline-suppr",
                "--suppress=missingIncludeSystem",
                "--suppress=missingInclude",
                "--suppress=unknownMacro",
                "--suppress=syntaxError",
                "--suppress=constParameterPointer",
                "--suppress=constVariablePointer",
                "-D__CPU_X64__", "-D__LINUX__", "-DVSF_DRIVER_HEADER=\"common_reg_driver.h\"",
                "-I", "source", "-I", "test/spec_regress/hal/driver/common/regression",
                *sa_srcs,
            ], text=True, capture_output=True)
            cc_out = (cc.stdout + cc.stderr).strip()
            print(cc_out)

            ct = subprocess.run([
                "clang-tidy", "-p", bdir,
                "--checks=-*,clang-analyzer-core.*,clang-analyzer-deadcode.*,bugprone-suspicious-*,bugprone-use-after-move",
                *sa_srcs,
            ], text=True, capture_output=True)
            ct_out = (ct.stdout + ct.stderr).strip()
            print(ct_out)

            if args.summary_out:
                with open(args.summary_out, "a", encoding="utf-8", newline="\n") as f:
                    f.write(f"## Static Analysis ({s['name']})\n### cppcheck\n```\n{cc_out}\n```\n### clang-tidy\n```\n{ct_out}\n```\n")

    elif args.mode == "mutate":
        for s in suites:
            mut_srcs = s.get("mutation_sources") or []
            if not mut_srcs:
                continue
            bdir = os.path.join(args.build_root, f"mut_{s['name']}")
            run_cmd(["cmake", "-G", "Ninja", f"-DCMAKE_C_COMPILER={args.compiler}",
                     "-S", s["source_dir"], "-B", bdir])
            cmd = [
                sys.executable, "test/c_mutate.py",
                "--build-dir", bdir,
                "--max-per-file", str(args.max_mutants_per_file),
                "--jobs", str(args.jobs),
            ]
            if args.summary_out:
                cmd += ["--summary-out", args.summary_out]
            if args.badge_json:
                cmd += ["--badge-json", args.badge_json]
            cmd += ["--files", *mut_srcs]
            run_cmd(cmd)

    return 0


if __name__ == "__main__":
    sys.exit(main())

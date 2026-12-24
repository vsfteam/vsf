#!/usr/bin/env python3
import argparse
import fnmatch
import hashlib
import json
import os
import pathlib
import re
import shutil
import signal
import subprocess
import sys
import time


DEFAULT_TLC_CONFIG = {
    "maxHeap": "-Xmx4g",
    "stackSize": "-Xss4m",
    "workers": 1,
}


def _strip_comment(line):
    in_single = False
    in_double = False
    escaped = False
    for i, ch in enumerate(line):
        if escaped:
            escaped = False
            continue
        if ch == "\\" and in_double:
            escaped = True
            continue
        if ch == "'" and not in_double:
            in_single = not in_single
        elif ch == '"' and not in_single:
            in_double = not in_double
        elif ch == "#" and not in_single and not in_double:
            if i == 0 or line[i - 1].isspace():
                return line[:i].rstrip()
    return line.rstrip()


def _parse_scalar(raw):
    s = raw.strip()
    if not s or s in ("null", "~"):
        return None
    if s == "true":
        return True
    if s == "false":
        return False
    if len(s) >= 2 and s[0] == '"' and s[-1] == '"':
        return json.loads(s)
    if len(s) >= 2 and s[0] == "'" and s[-1] == "'":
        return s[1:-1].replace("''", "'")
    if s.startswith("[") and s.endswith("]"):
        inner = s[1:-1].strip()
        if not inner:
            return []
        items = []
        cur = []
        in_s = False
        in_d = False
        esc = False
        for ch in inner:
            if esc:
                cur.append(ch)
                esc = False
                continue
            if ch == "\\" and in_d:
                cur.append(ch)
                esc = True
                continue
            if ch == "'" and not in_d:
                in_s = not in_s
                cur.append(ch)
            elif ch == '"' and not in_s:
                in_d = not in_d
                cur.append(ch)
            elif ch == "," and not in_s and not in_d:
                items.append(_parse_scalar("".join(cur)))
                cur = []
            else:
                cur.append(ch)
        if cur:
            items.append(_parse_scalar("".join(cur)))
        return items
    if re.fullmatch(r"-?\d+", s):
        return int(s)
    return s


def _split_kv(text):
    in_single = False
    in_double = False
    escaped = False
    for i, ch in enumerate(text):
        if escaped:
            escaped = False
            continue
        if ch == "\\" and in_double:
            escaped = True
            continue
        if ch == "'" and not in_double:
            in_single = not in_single
        elif ch == '"' and not in_single:
            in_double = not in_double
        elif ch == ":" and not in_single and not in_double:
            if i + 1 == len(text) or text[i + 1].isspace():
                return text[:i].strip(), text[i + 1 :].strip()
    raise ValueError(f"invalid mapping line: {text!r}")


_SCRIPTS_DIR = pathlib.Path(__file__).resolve().parent
DEFAULT_QUINT_ROOT = _SCRIPTS_DIR.parent / "quint"
if str(_SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPTS_DIR))

from spec_autodiscover import (  # noqa: E402
    format_path_ref,
    is_excluded_rel,
    parse_bool_flag,
    split_kv_line,
)

_KNOWN_QUINT_KEYS = frozenset({
    "module", "expect", "invariant", "invariants", "inductive_invariant",
    "temporal", "init", "step", "backend", "max_steps", "smoke", "skip",
    "id", "repo", "source", "suite",
})
_PREFERRED_INVARIANT_NAMES = (
    "invAll",
    "invAllConc",
    "invSafety",
    "invInductive",
    "invSelfCheck",
)
_RE_MUT_MODULE = re.compile(r"(?:^|_)mut\d*_|_m_")


def _parse_quint_directives(raw_text):
    """Parse // @quint, // @quint-json, and /* @quint ... */ directives."""
    lines = raw_text.splitlines()
    explicit = {}
    adjacent = {}
    pending = []
    file_meta = {"entries": [], "skip_modules": set()}

    def _apply_kv(target, pairs):
        for k, v in pairs:
            if k in ("invariants", "temporal"):
                target[k] = [x.strip() for x in re.split(r"[,\s]+", v) if x.strip()]
            elif k == "invariant":
                if "," in v:
                    target["invariants"] = [x.strip() for x in v.split(",") if x.strip()]
                else:
                    target["invariant"] = v.strip()
            elif k == "max_steps":
                target["max_steps"] = int(v)
            elif k in ("smoke", "skip"):
                target[k] = parse_bool_flag(v)
            else:
                target[k] = v

    def _consume_directive_line(body):
        if body.startswith("@quint-json") and (len(body) == 11 or body[11].isspace() or body[11] == "{"):
            payload = json.loads(body[len("@quint-json") :].strip())
            if isinstance(payload, dict):
                for fk in ("suite", "repo", "source"):
                    if fk in payload:
                        file_meta[fk] = payload[fk]
                for sk in payload.get("skip", []):
                    file_meta["skip_modules"].add(str(sk))
                for ent in payload.get("entries", []):
                    file_meta["entries"].append(dict(ent))
            return
        if body == "@quint" or (body.startswith("@quint") and body[6].isspace()):
            rest = body[len("@quint") :].strip()
            if rest:
                pairs = split_kv_line(rest, _KNOWN_QUINT_KEYS)
                kv_dict = dict(pairs)
                if "module" in kv_dict:
                    _apply_kv(explicit.setdefault(kv_dict["module"], {}), pairs)
                else:
                    pending.append(pairs)

    i = 0
    n = len(lines)
    while i < n:
        stripped = lines[i].strip()
        if stripped.startswith("//"):
            _consume_directive_line(stripped[2:].strip())
            i += 1
            continue
        if stripped.startswith("/*"):
            block_lines = []
            while i < n:
                block_lines.append(lines[i])
                if "*/" in lines[i]:
                    break
                i += 1
            block = "\n".join(block_lines)
            start = block.find("/*") + 2
            end = block.rfind("*/")
            inner = block[start:end] if end > start else block[start:]
            for bl in inner.splitlines():
                bs = bl.strip()
                if bs.startswith("*"):
                    bs = bs[1:].lstrip()
                _consume_directive_line(bs)
            i += 1
            continue
        if not stripped:
            i += 1
            continue
        m_mod = re.match(r"^\s*module\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:\{|$)", lines[i])
        if m_mod and pending:
            target = adjacent.setdefault(m_mod.group(1), {})
            for pairs in pending:
                _apply_kv(target, pairs)
            pending.clear()
        else:
            pending.clear()
        i += 1

    merged = {}
    for mod_name in set(adjacent) | set(explicit):
        merged[mod_name] = {**adjacent.get(mod_name, {}), **explicit.get(mod_name, {})}
    return merged, explicit, file_meta


def _extract_qnt_modules(cleaned_text):
    """Extract module metadata {name: dict} from comment-stripped Quint source."""
    modules = {}
    for m in re.finditer(r"^\s*module\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{", cleaned_text, re.M):
        name = m.group(1)
        i = m.end()
        depth = 1
        in_str = False
        esc = False
        n = len(cleaned_text)
        while i < n and depth > 0:
            ch = cleaned_text[i]
            if in_str:
                if esc:
                    esc = False
                elif ch == "\\":
                    esc = True
                elif ch == '"':
                    in_str = False
            else:
                if ch == '"':
                    in_str = True
                elif ch == "{":
                    depth += 1
                elif ch == "}":
                    depth -= 1
            i += 1
        body = cleaned_text[m.end() : max(m.end(), i - 1)]
        has_const = bool(re.search(r"^\s*const\s+", body, re.M))
        has_init = bool(re.search(r"^\s*(?:action\s+init|init\s*=)\b", body, re.M))
        imports = re.findall(r"^\s*import\s+([A-Za-z_][A-Za-z0-9_]*)", body, re.M)
        inv_decls = re.findall(r"^\s*invariant\s+([A-Za-z_][A-Za-z0-9_]*)\b", body, re.M)
        val_invs = re.findall(r"^\s*(?:pure\s+)?val\s+(inv[A-Z0-9_][A-Za-z0-9_]*)\b", body, re.M)
        all_invs = list(dict.fromkeys([*inv_decls, *val_invs]))
        modules[name] = {
            "has_const": has_const,
            "has_init": has_init,
            "imports": imports,
            "invariants": all_invs,
        }
    return modules


def _collect_visible_invariants(mod_name, modules):
    queue = [mod_name]
    seen = set()
    invs = []
    while queue:
        cur = queue.pop(0)
        if cur in seen or cur not in modules:
            continue
        seen.add(cur)
        for inv in modules[cur]["invariants"]:
            if inv not in invs:
                invs.append(inv)
        for imp in modules[cur]["imports"]:
            if imp not in seen:
                queue.append(imp)
    for pref in _PREFERRED_INVARIANT_NAMES:
        if pref in invs:
            return [pref]
    return invs


def discover_quint_entries(spec_root, repo_root):
    """Auto-discover **/*.qnt modules under spec_root with @quint / @quint-json overrides."""
    spec_root_res = pathlib.Path(spec_root).resolve()
    repo_root_res = pathlib.Path(repo_root).resolve()
    default_repo = repo_root_res.name
    entries = []
    used_ids = set()

    for qnt_path in sorted(spec_root_res.rglob("*.qnt")):
        if not qnt_path.is_file():
            continue
        rel_spec = qnt_path.relative_to(spec_root_res)
        if is_excluded_rel(rel_spec):
            continue
        raw_text = qnt_path.read_text(encoding="utf-8", errors="replace")
        overrides, explicit_overrides, file_meta = _parse_quint_directives(raw_text)
        cleaned = _strip_qnt_comments(raw_text)
        modules = _extract_qnt_modules(cleaned)
        file_ref = format_path_ref(qnt_path, repo_root_res)
        default_suite = str(file_meta.get("suite") or (rel_spec.parts[0] if len(rel_spec.parts) > 1 else "default"))

        covered_modules = set()
        for raw_ent in file_meta["entries"]:
            ent = dict(raw_ent)
            ent.setdefault("file", file_ref)
            ent.setdefault("suite", default_suite)
            ent.setdefault("source", file_meta.get("source", file_ref))
            ent.setdefault("smoke", False)
            norm = normalize_entry(ent, str(file_meta.get("repo", default_repo)))
            if norm.get("main"):
                covered_modules.add(norm["main"])
            if norm["id"] in used_ids:
                raise ValueError(f"duplicate entry id: {norm['id']}")
            used_ids.add(norm["id"])
            entries.append(norm)

        for mod_name, info in modules.items():
            if mod_name in covered_modules or mod_name in file_meta["skip_modules"]:
                continue
            ov = overrides.get(mod_name, {})
            if ov.get("skip"):
                continue
            is_explicit = mod_name in explicit_overrides
            if not is_explicit:
                if info["has_const"] or (not info["has_init"] and not info["imports"]):
                    continue

            expect = ov.get("expect")
            if not expect:
                expect = "violation" if _RE_MUT_MODULE.search(mod_name) else "pass"

            entry = {
                "file": file_ref,
                "main": mod_name,
                "expect": expect,
                "source": ov.get("source", file_meta.get("source", file_ref)),
                "smoke": bool(ov.get("smoke", False)),
                "suite": str(ov.get("suite", default_suite)),
            }
            for k in ("id", "repo", "init", "step", "backend", "max_steps", "inductive_invariant", "invariant", "invariants", "temporal"):
                if k in ov:
                    entry[k] = ov[k]

            if not any(k in entry for k in ("invariant", "invariants", "inductive_invariant", "temporal")):
                invs = _collect_visible_invariants(mod_name, modules)
                if invs:
                    entry["invariants"] = invs

            norm = normalize_entry(entry, str(file_meta.get("repo", default_repo)))
            if norm["id"] in used_ids and "id" not in ov:
                base_id = f"{qnt_path.stem}_{norm['id']}"
                cand_id = base_id
                suffix = 2
                while cand_id in used_ids:
                    cand_id = f"{base_id}_{suffix}"
                    suffix += 1
                norm["id"] = cand_id
            used_ids.add(norm["id"])
            entries.append(norm)
    return entries


def load_entries_from_source(manifest_arg, root_arg, repo_root, *, discover=False):
    """Load Quint entries from YAML/JSON manifest, directory auto-discovery, or both."""
    manifest_path = pathlib.Path(manifest_arg) if manifest_arg else None
    discover_root = pathlib.Path(root_arg) if root_arg else None

    if manifest_path is not None and manifest_path.is_dir():
        if discover_root is None:
            discover_root = manifest_path
        manifest_path = None

    entries = []
    seen_ids = set()
    seen_keys = set()
    repo_root_res = pathlib.Path(repo_root).resolve()

    if manifest_path is not None:
        doc = parse_manifest(manifest_path)
        default_repo = doc.get("repo", "")
        for raw_e in doc.get("entries", []):
            norm = normalize_entry(raw_e, default_repo)
            if norm["id"] in seen_ids:
                raise ValueError(f"duplicate entry id: {norm['id']}")
            seen_ids.add(norm["id"])
            qnt_res = (repo_root_res / norm["file"]).resolve()
            seen_keys.add((qnt_res, norm.get("main", ""), norm.get("init", "init"), norm.get("step", "step")))
            seen_keys.add((qnt_res, norm.get("main", "")))
            entries.append(norm)

    if manifest_path is None or discover or discover_root is not None:
        scan_root = discover_root if discover_root is not None else manifest_path.parent
        for cand in discover_quint_entries(scan_root, repo_root_res):
            qnt_res = (repo_root_res / cand["file"]).resolve()
            key_mod = (qnt_res, cand.get("main", ""))
            if cand["id"] in seen_ids or key_mod in seen_keys:
                continue
            seen_ids.add(cand["id"])
            entries.append(cand)

    return entries


def parse_manifest(path):
    raw = pathlib.Path(path).read_text(encoding="utf-8")
    stripped = raw.lstrip()
    if stripped.startswith("{") or stripped.startswith("["):
        data = json.loads(raw)
        if isinstance(data, list):
            return {"entries": data}
        return data

    doc = {}
    entries = []
    in_entries = False
    current = None
    block_list_key = None
    block_list_indent = None

    for lineno, orig in enumerate(raw.splitlines(), 1):
        line = _strip_comment(orig)
        if not line.strip():
            continue
        indent = len(line) - len(line.lstrip(" "))
        content = line.lstrip(" ")

        if block_list_key is not None:
            if indent > block_list_indent and content.startswith("- "):
                current[block_list_key].append(_parse_scalar(content[2:]))
                continue
            block_list_key = None
            block_list_indent = None

        if indent == 0 and not content.startswith("- "):
            key, val = _split_kv(content)
            if key == "entries" and not val:
                in_entries = True
                doc["entries"] = entries
                continue
            in_entries = False
            doc[key] = _parse_scalar(val)
            continue

        if content.startswith("- "):
            if not in_entries and "entries" not in doc:
                in_entries = True
                doc["entries"] = entries
            current = {}
            entries.append(current)
            rest = content[2:].strip()
            if rest:
                key, val = _split_kv(rest)
                if not val:
                    current[key] = []
                    block_list_key = key
                    block_list_indent = indent
                else:
                    current[key] = _parse_scalar(val)
            continue

        if current is None:
            raise ValueError(f"{path}:{lineno}: unexpected indented line: {orig!r}")

        key, val = _split_kv(content)
        if not val:
            current[key] = []
            block_list_key = key
            block_list_indent = indent
        else:
            current[key] = _parse_scalar(val)

    if "entries" not in doc:
        doc["entries"] = entries
    return doc


def normalize_entry(raw, default_repo):
    entry = dict(raw)
    entry.setdefault("repo", default_repo or "")
    entry.setdefault("init", "init")
    entry.setdefault("step", "step")
    entry.setdefault("backend", "tlc")
    entry.setdefault("source", "")
    if "id" not in entry or not entry["id"]:
        stem = pathlib.Path(entry["file"]).stem
        main = entry.get("main") or stem
        entry["id"] = f"{main}_{entry['init']}_{entry['step']}"
    if entry["expect"] not in ("pass", "violation", "TIMEOUT"):
        raise ValueError(f"entry {entry['id']}: invalid expect {entry['expect']!r}")
    if entry["backend"] not in ("tlc", "apalache"):
        raise ValueError(f"entry {entry['id']}: invalid backend {entry['backend']!r}")
    return entry


def matches_only(entry, filters):
    if not filters:
        return True
    haystacks = [
        str(entry.get("id", "")),
        str(entry.get("file", "")),
        str(entry.get("main", "")),
        str(entry.get("source", "")),
        str(entry.get("repo", "")),
    ]
    for f in filters:
        fl = f.lower()
        is_glob = ("*" in fl) or ("?" in fl)
        for h in haystacks:
            hl = h.lower()
            if is_glob:
                if fnmatch.fnmatch(hl, fl):
                    return True
            else:
                if fl in hl:
                    return True
    return False


def build_command(entry, repo_root, quint_bin, tlc_config_path, port, out_itf_path=None):
    qnt_path = (pathlib.Path(repo_root) / entry["file"]).resolve()
    backend = entry["backend"]
    cmd = [
        quint_bin,
        "verify",
        str(qnt_path),
        f"--backend={backend}",
        "--server-endpoint",
        f"localhost:{port}",
        "--verbosity=3",
    ]
    if backend == "tlc" and tlc_config_path:
        cmd.extend(["--tlc-config", str(tlc_config_path)])
    if out_itf_path and backend == "apalache":
        cmd.extend(["--out-itf", str(out_itf_path)])
    if entry.get("main"):
        cmd.extend(["--main", str(entry["main"])])
    if entry.get("init"):
        cmd.extend(["--init", str(entry["init"])])
    if entry.get("step"):
        cmd.extend(["--step", str(entry["step"])])
    if entry.get("max_steps") is not None:
        cmd.extend(["--max-steps", str(entry["max_steps"])])
    if entry.get("inductive_invariant"):
        cmd.extend(["--inductive-invariant", str(entry["inductive_invariant"])])

    has_inv = False
    if entry.get("invariant"):
        has_inv = True
        cmd.extend(["--invariant", str(entry["invariant"])])
    if entry.get("invariants"):
        invs = entry["invariants"]
        if isinstance(invs, str):
            invs = [x for x in re.split(r"[,\s]+", invs.strip()) if x]
        if invs:
            has_inv = True
            cmd.append("--invariants")
            cmd.extend(str(x) for x in invs)

    if entry.get("temporal"):
        temps = entry["temporal"]
        if isinstance(temps, list):
            temp_arg = ",".join(str(x) for x in temps)
        else:
            temp_arg = str(temps)
        if not has_inv and not entry.get("inductive_invariant"):
            cmd.append("--no-invariant")
        cmd.extend(["--temporal", temp_arg])

    return cmd


def classify_output(rc, output, timed_out):
    if timed_out:
        return "TIMEOUT", "-"

    states = "-"
    matches = re.findall(
        r"(\d+)\s+states generated,\s+(\d+)\s+distinct states found", output
    )
    if matches:
        distinct = int(matches[-1][1])
        states = f"{distinct:,}"
    else:
        m_init = re.search(r"Finished computing initial states:\s*(\d+)\s+distinct", output)
        if m_init:
            states = f"{int(m_init.group(1)):,}"

    if rc == 0:
        if (
            "[ok] No violation found" in output
            or "Model checking completed. No error has been found" in output
            or "The outcome is: NoError" in output
        ):
            return "pass", states
        return "error", states

    if (
        "[violation] Found an issue" in output
        or "error: found a counterexample" in output
        or "Temporal properties were violated." in output
        or re.search(r"Error:\s+(?:Invariant|Action|Temporal)\b.*violated", output)
        or "The outcome is: Error" in output
    ):
        return "violation", states

    return "error", states


def format_property(entry):
    parts = []
    if entry.get("inductive_invariant"):
        parts.append(f"ind:{entry['inductive_invariant']}")
    if entry.get("invariant"):
        parts.append(str(entry["invariant"]))
    if entry.get("invariants"):
        invs = entry["invariants"]
        if isinstance(invs, list):
            parts.append(" ".join(str(x) for x in invs))
        else:
            parts.append(str(invs))
    if entry.get("temporal"):
        temps = entry["temporal"]
        if isinstance(temps, list):
            parts.append("temporal:" + ",".join(str(x) for x in temps))
        else:
            parts.append(f"temporal:{temps}")
    return "; ".join(parts)


def render_table(results, skipped_apalache, total_elapsed):
    lines = [
        "| ID | 仓 | 后端 | 期望 | 实际 | 状态数 | 耗时 | 结果 | 出处 |",
        "|---|---|---|---|---|---:|---:|---|---|",
    ]
    ok_cnt = 0
    expected_timeout_cnt = 0
    mismatch_cnt = 0
    for r in results:
        if r["match"]:
            if r["expect"] == "TIMEOUT":
                expected_timeout_cnt += 1
                status = "TIMEOUT(expected)"
            else:
                ok_cnt += 1
                status = "OK"
        else:
            mismatch_cnt += 1
            status = "MISMATCH"
        lines.append(
            f"| `{r['id']}` | {r['repo']} | {r['backend']} | {r['expect']} | {r['actual']} "
            f"| {r['states']} | {r['duration']:.1f}s | {status} | {r['source']} |"
        )
    lines.append("")
    extra = f"，预期超时 {expected_timeout_cnt}（不计通过）" if expected_timeout_cnt else ""
    lines.append(
        f"总计执行 {len(results)} 项：符合预期 {ok_cnt}{extra}，不符 {mismatch_cnt}，"
        f"跳过 Apalache {skipped_apalache}，总耗时 {total_elapsed:.1f}s。"
    )
    return "\n".join(lines) + "\n"


def _resolve_tlc_config_spec(arg):
    if not arg:
        return None, (json.dumps(DEFAULT_TLC_CONFIG, sort_keys=True) + "\n").encode("utf-8")
    p = pathlib.Path(arg)
    if p.is_file():
        return p.resolve(), p.read_bytes()
    parsed = json.loads(arg)
    return None, (json.dumps(parsed, sort_keys=True) + "\n").encode("utf-8")


def _ensure_tlc_config_file(existing_path, config_bytes, log_dir):
    if existing_path is not None:
        return existing_path
    out_path = pathlib.Path(log_dir) / "_tlc_config.json"
    out_path.write_bytes(config_bytes)
    return out_path.resolve()


def _strip_qnt_comments(text):
    out = []
    i = 0
    n = len(text)
    in_str = False
    while i < n:
        ch = text[i]
        if in_str:
            out.append(ch)
            if ch == "\\" and i + 1 < n:
                out.append(text[i + 1])
                i += 2
                continue
            if ch == '"':
                in_str = False
            i += 1
            continue
        if ch == '"':
            in_str = True
            out.append(ch)
            i += 1
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            i += 2
            while i < n and text[i] != "\n":
                i += 1
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                i += 1
            i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def _path_key(path, repo_root):
    try:
        return path.resolve().relative_to(repo_root.resolve()).as_posix()
    except ValueError:
        return path.resolve().as_posix()


def collect_qnt_closure(qnt_path, repo_root):
    root = pathlib.Path(repo_root).resolve()
    start = pathlib.Path(qnt_path).resolve()
    queue = [start]
    seen = set()
    records = []
    while queue:
        cur = queue.pop(0)
        key = _path_key(cur, root)
        if key in seen:
            continue
        seen.add(key)
        if not cur.is_file():
            records.append([key, "MISSING"])
            continue
        raw = cur.read_bytes()
        digest = hashlib.sha256(raw).hexdigest()
        records.append([key, digest])
        cleaned = _strip_qnt_comments(raw.decode("utf-8", errors="replace"))
        for m in re.finditer(r'\bfrom\s+"([^"]+)"', cleaned):
            spec = m.group(1)
            base = cur.parent
            if spec.endswith(".qnt"):
                nxt = (base / spec).resolve()
            else:
                cand_qnt = (base / f"{spec}.qnt").resolve()
                cand_raw = (base / spec).resolve()
                nxt = cand_qnt if cand_qnt.is_file() or not cand_raw.is_file() else cand_raw
            if _path_key(nxt, root) not in seen:
                queue.append(nxt)
    records.sort(key=lambda item: item[0])
    return records


def get_git_head(repo_root):
    try:
        proc = subprocess.run(
            ["git", "-C", str(repo_root), "rev-parse", "HEAD"],
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            timeout=5,
            check=False,
        )
        if proc.returncode == 0:
            return proc.stdout.strip()
    except (OSError, subprocess.SubprocessError):
        pass
    return ""


def _normalize_cmd_args(cmd, qnt_path, rel_file):
    qnt_str = str(pathlib.Path(qnt_path).resolve())
    args_out = []
    i = 1
    while i < len(cmd):
        tok = cmd[i]
        if tok in ("--server-endpoint", "--tlc-config") and i + 1 < len(cmd):
            i += 2
            continue
        if tok.startswith("--server-endpoint=") or tok.startswith("--tlc-config="):
            i += 1
            continue
        args_out.append(rel_file if tok == qnt_str else tok)
        i += 1
    return args_out


def compute_resume_fingerprint(entry, cmd, repo_root, tlc_config_sha256, git_head):
    qnt_path = (pathlib.Path(repo_root) / entry["file"]).resolve()
    rel_file = _path_key(qnt_path, pathlib.Path(repo_root))
    invs = entry.get("invariants")
    if isinstance(invs, str):
        invs = [x for x in re.split(r"[,\s]+", invs.strip()) if x]
    elif isinstance(invs, list):
        invs = [str(x) for x in invs]
    temps = entry.get("temporal")
    if isinstance(temps, list):
        temps = [str(x) for x in temps]
    elif temps is not None:
        temps = [str(temps)]
    payload = {
        "id": entry["id"],
        "file": rel_file,
        "backend": entry["backend"],
        "main": entry.get("main"),
        "init": entry.get("init"),
        "step": entry.get("step"),
        "max_steps": entry.get("max_steps"),
        "inductive_invariant": entry.get("inductive_invariant"),
        "invariant": entry.get("invariant"),
        "invariants": invs,
        "temporal": temps,
        "tlc_config_sha256": tlc_config_sha256 if entry["backend"] == "tlc" else "",
        "git_head": git_head,
        "cmd_args": _normalize_cmd_args(cmd, qnt_path, rel_file),
        "files": collect_qnt_closure(qnt_path, repo_root),
    }
    encoded = json.dumps(payload, sort_keys=True, separators=(",", ":")).encode("utf-8")
    return hashlib.sha256(encoded).hexdigest()


def _collect_qnt_declared_vars(qnt_path, repo_root):
    var_names = set()
    for rel_path, _ in collect_qnt_closure(qnt_path, repo_root):
        p = (pathlib.Path(repo_root) / rel_path).resolve()
        if not p.is_file():
            continue
        cleaned = _strip_qnt_comments(p.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r"\bvar\s+([A-Za-z_][A-Za-z0-9_]*)\s*:", cleaned):
            var_names.add(m.group(1))
    return sorted(var_names, key=len, reverse=True)


def _split_top_level(text, sep):
    items = []
    cur = []
    depth_paren = 0
    depth_brack = 0
    depth_brace = 0
    depth_ang = 0
    in_str = False
    esc = False
    i = 0
    n = len(text)
    sep_len = len(sep)
    while i < n:
        ch = text[i]
        if in_str:
            cur.append(ch)
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == '"':
                in_str = False
            i += 1
            continue
        if ch == '"':
            in_str = True
            cur.append(ch)
            i += 1
            continue
        if text[i : i + 2] == "<<":
            depth_ang += 1
            cur.append("<<")
            i += 2
            continue
        if text[i : i + 2] == ">>" and depth_ang > 0:
            depth_ang -= 1
            cur.append(">>")
            i += 2
            continue
        if ch == "(":
            depth_paren += 1
        elif ch == ")" and depth_paren > 0:
            depth_paren -= 1
        elif ch == "[":
            depth_brack += 1
        elif ch == "]" and depth_brack > 0:
            depth_brack -= 1
        elif ch == "{":
            depth_brace += 1
        elif ch == "}" and depth_brace > 0:
            depth_brace -= 1
        if (
            depth_paren == 0
            and depth_brack == 0
            and depth_brace == 0
            and depth_ang == 0
            and text[i : i + sep_len] == sep
        ):
            items.append("".join(cur).strip())
            cur = []
            i += sep_len
            continue
        cur.append(ch)
        i += 1
    tail = "".join(cur).strip()
    if tail:
        items.append(tail)
    return items


def _parse_tla_value(raw):
    s = raw.strip()
    if s == "TRUE":
        return True
    if s == "FALSE":
        return False
    if re.fullmatch(r"-?\d+", s):
        return {"#bigint": s}
    if len(s) >= 2 and s[0] == '"' and s[-1] == '"':
        return json.loads(s)
    if s.startswith("<<") and s.endswith(">>"):
        inner = s[2:-2].strip()
        if not inner:
            return []
        return [_parse_tla_value(part) for part in _split_top_level(inner, ",")]
    if s.startswith("{") and s.endswith("}"):
        inner = s[1:-1].strip()
        if not inner:
            return {"#set": []}
        return {"#set": [_parse_tla_value(part) for part in _split_top_level(inner, ",")]}
    if s.startswith("[") and s.endswith("]"):
        inner = s[1:-1].strip()
        if not inner:
            return {}
        rec = {}
        for part in _split_top_level(inner, ","):
            kv = _split_top_level(part, "|->")
            if len(kv) == 2:
                rec[kv[0].strip()] = _parse_tla_value(kv[1])
        return rec
    if s.startswith("(") and s.endswith(")"):
        inner = s[1:-1].strip()
        if ":>" in inner:
            pairs = []
            for part in _split_top_level(inner, "@@"):
                kv = _split_top_level(part, ":>")
                if len(kv) == 2:
                    pairs.append([_parse_tla_value(kv[0]), _parse_tla_value(kv[1])])
            return {"#map": pairs}
        return _parse_tla_value(inner)
    return s


def _normalize_tlc_var(tla_name, main_name, declared_vars):
    for v in declared_vars:
        if tla_name == v or tla_name.endswith(f"_{v}"):
            return v
    if main_name and tla_name.startswith(main_name + "_"):
        tla_name = tla_name[len(main_name) + 1 :]
    if "_core_" in tla_name:
        return tla_name.split("_core_", 1)[1]
    return tla_name


def _normalize_tlc_action(header_text):
    hdr = header_text.strip()
    if hdr == "Initial predicate":
        return "init"
    token = hdr.split()[0] if hdr else ""
    m = re.search(r"(act[A-Za-z0-9]+)$", token)
    if m:
        return m.group(1)
    if "_core_" in token:
        return token.split("_core_", 1)[1]
    return token


def parse_tlc_trace_to_itf(output, entry, repo_root):
    lines = output.splitlines()
    states_raw = []
    cur_state = None
    cur_var = None
    cur_val_lines = []

    def _flush_var():
        nonlocal cur_var, cur_val_lines
        if cur_state is not None and cur_var is not None:
            cur_state["vars"][cur_var] = " ".join(x.strip() for x in cur_val_lines).strip()
        cur_var = None
        cur_val_lines = []

    for line in lines:
        m_st = re.match(r"^State\s+(\d+):\s*<(.+)>\s*$", line)
        if m_st:
            _flush_var()
            cur_state = {
                "index": int(m_st.group(1)) - 1,
                "header": m_st.group(2).strip(),
                "vars": {},
            }
            states_raw.append(cur_state)
            continue
        if cur_state is None:
            continue
        if not line.strip():
            _flush_var()
            continue
        if re.match(r"^\d+\s+states generated\b", line) or line.startswith("Error:") or line.startswith("Back to state"):
            _flush_var()
            cur_state = None
            continue
        m_var = re.match(r"^/\\\s+([A-Za-z0-9_]+)\s*=\s*(.*)$", line)
        if m_var:
            _flush_var()
            cur_var = m_var.group(1)
            cur_val_lines = [m_var.group(2)]
        elif cur_var is not None and (line.startswith("  ") or line.startswith("\t")):
            cur_val_lines.append(line.strip())
        else:
            _flush_var()

    _flush_var()
    if not states_raw:
        return None

    qnt_path = (pathlib.Path(repo_root) / entry["file"]).resolve()
    declared_vars = _collect_qnt_declared_vars(qnt_path, repo_root)
    main_name = str(entry.get("main") or "")
    itf_vars = []
    seen_vars = set()
    itf_states = []
    for st in states_raw:
        obj = {
            "#meta": {
                "index": st["index"],
                "action": _normalize_tlc_action(st["header"]),
                "tlc_header": st["header"],
            }
        }
        for raw_k, raw_v in st["vars"].items():
            norm_k = _normalize_tlc_var(raw_k, main_name, declared_vars)
            if norm_k not in seen_vars:
                seen_vars.add(norm_k)
                itf_vars.append(norm_k)
            obj[norm_k] = _parse_tla_value(raw_v)
        itf_states.append(obj)

    return {
        "#meta": {
            "format": "ITF",
            "format-description": "https://apalache-mc.org/docs/adr/015adr-trace.html",
            "id": entry["id"],
            "main": main_name,
            "backend": entry["backend"],
            "expect": entry["expect"],
            "property": format_property(entry),
            "source": entry["file"],
        },
        "vars": itf_vars,
        "states": itf_states,
    }


def parse_resumable_log(existing, entry_id, fingerprint):
    m_id = re.search(r"^# id:\s*(.+)$", existing, re.M)
    m_fp = re.search(r"^# fingerprint:\s*([0-9a-f]{64})$", existing, re.M)
    m_rc = re.search(r"^# rc:\s*(-?\d+)", existing, re.M)
    m_el = re.search(r"^# elapsed:\s*([\d.]+)s", existing, re.M)
    if not (m_id and m_fp and m_rc):
        return None
    if m_id.group(1).strip() != entry_id or m_fp.group(1) != fingerprint:
        return None
    rc = int(m_rc.group(1))
    elapsed = float(m_el.group(1)) if m_el else 0.0
    timed_out = "[spec_regress] TIMEOUT" in existing
    return rc, elapsed, timed_out


def main():
    parser = argparse.ArgumentParser(
        description="Serial Quint specification regression runner (stdlib only)."
    )
    parser.add_argument(
        "manifest",
        nargs="?",
        default=None,
        help="Path to YAML/JSON manifest or directory of .qnt files.",
    )
    parser.add_argument(
        "--root",
        default=None,
        help="Directory of .qnt files to auto-discover (standalone or merged with manifest).",
    )
    parser.add_argument(
        "--discover",
        action="store_true",
        help="Also auto-discover **/*.qnt alongside a manifest file.",
    )
    parser.add_argument(
        "--suite",
        action="append",
        default=[],
        help="Filter entries by suite name (comma-separated or repeatable; e.g. hal, kernel).",
    )
    parser.add_argument(
        "--smoke",
        action="store_true",
        help="Only run entries tagged with smoke=true.",
    )
    parser.add_argument(
        "--source-root",
        default=None,
        help="Alias for --repo-root used to resolve relative .qnt paths.",
    )
    parser.add_argument(
        "--repo-root",
        default=".",
        help="Repository root used to resolve relative .qnt paths.",
    )
    parser.add_argument(
        "--log-dir",
        default="spec_regress_logs",
        help="Directory for per-entry raw logs and temporary work dir.",
    )
    parser.add_argument(
        "--tmp-dir",
        default="",
        help="Disk directory for per-entry quint/TLC/Java temp files (default: <log-dir>/_tmp).",
    )
    parser.add_argument(
        "--summary-out",
        default="",
        help="Optional file path to write the Markdown summary table.",
    )
    parser.add_argument(
        "--only",
        action="append",
        default=[],
        help="Filter entries by substring or glob (comma-separated or repeatable).",
    )
    parser.add_argument(
        "--only-file",
        action="append",
        default=[],
        help="Path to newline-delimited filter list (# comments and blank lines ignored).",
    )
    parser.add_argument(
        "--list",
        action="store_true",
        help="List matched entries without running quint.",
    )
    parser.add_argument(
        "--with-apalache",
        action="store_true",
        help="Include backend=apalache entries (skipped by default).",
    )
    parser.add_argument(
        "--tlc-config",
        default="",
        help="Path to TLC config JSON file or inline JSON string.",
    )
    parser.add_argument(
        "--base-port",
        type=int,
        default=18900,
        help="Starting localhost port for per-entry quint --server-endpoint.",
    )
    parser.add_argument(
        "--timeout",
        type=int,
        default=900,
        help="Per-entry timeout in seconds (default 900).",
    )
    parser.add_argument(
        "--resume",
        action="store_true",
        help="Reuse existing completed logs in --log-dir and run only remaining entries.",
    )
    parser.add_argument(
        "--quint-bin",
        default="quint",
        help="Path or executable name for quint.",
    )
    parser.add_argument(
        "--export-itf",
        default="",
        help="Directory to write exported ITF JSON counterexample/witness traces.",
    )
    args = parser.parse_args()
    root_arg = args.root
    if args.manifest is None and root_arg is None:
        if DEFAULT_QUINT_ROOT.is_dir():
            root_arg = str(DEFAULT_QUINT_ROOT)
        else:
            parser.error("either a manifest/directory path or --root <dir> is required")

    repo_root_arg = args.source_root if args.source_root is not None else args.repo_root
    all_entries = load_entries_from_source(
        args.manifest,
        root_arg,
        repo_root_arg,
        discover=args.discover,
    )
    suites = {tok.strip() for item in args.suite for tok in item.split(",") if tok.strip()}
    if suites and "all" not in suites:
        known_suites = {e.get("suite", "") for e in all_entries if e.get("suite")}
        unknown_suites = suites - known_suites
        if unknown_suites:
            parser.error(f"unknown suite(s): {', '.join(sorted(unknown_suites))}. Known: {', '.join(sorted(known_suites))}")
        all_entries = [e for e in all_entries if e.get("suite") in suites]
    if args.smoke:
        all_entries = [e for e in all_entries if e.get("smoke")]

    filters = []
    for item in args.only:
        for tok in item.split(","):
            tok = tok.strip()
            if tok:
                filters.append(tok)
    for list_path in args.only_file:
        raw_list = pathlib.Path(list_path).read_text(encoding="utf-8")
        for lineno, raw_line in enumerate(raw_list.splitlines(), 1):
            cleaned = _strip_comment(raw_line).strip()
            if not cleaned:
                continue
            for tok in cleaned.split(","):
                tok = tok.strip()
                if not tok:
                    continue
                if not any(matches_only(e, [tok]) for e in all_entries):
                    src_label = args.manifest or args.root
                    raise ValueError(
                        f"{list_path}:{lineno}: filter {tok!r} matched no entries in {src_label}"
                    )
                filters.append(tok)

    matched = [e for e in all_entries if matches_only(e, filters)]
    run_entries = []
    skipped_apalache = 0
    for e in matched:
        if e["backend"] == "apalache" and not args.with_apalache:
            skipped_apalache += 1
            continue
        run_entries.append(e)

    if args.list:
        print(
            f"# Matched {len(matched)} entries "
            f"({len(run_entries)} active, {skipped_apalache} apalache skipped)"
        )
        for e in matched:
            flag = " [SKIP:apalache]" if (e["backend"] == "apalache" and not args.with_apalache) else ""
            print(
                f"{e['id']}\t{e['repo']}\t{e['backend']}\t{e['expect']}\t"
                f"{e['file']}\t{e.get('main', '-')}\t{e['init']}/{e['step']}\t"
                f"{format_property(e)}{flag}"
            )
        return 0

    repo_root = pathlib.Path(repo_root_arg).resolve()
    log_dir = pathlib.Path(args.log_dir).resolve()
    export_itf_dir = pathlib.Path(args.export_itf).resolve() if args.export_itf else None
    if export_itf_dir is not None:
        export_itf_dir.mkdir(parents=True, exist_ok=True)
    work_dir = log_dir / "_work"
    tmp_root = pathlib.Path(args.tmp_dir).resolve() if args.tmp_dir else (log_dir / "_tmp")
    tlc_existing_path, tlc_config_bytes = _resolve_tlc_config_spec(args.tlc_config)
    tlc_config_sha256 = hashlib.sha256(tlc_config_bytes).hexdigest()
    tlc_config_path = tlc_existing_path
    git_head = get_git_head(repo_root)
    dirs_ready = False

    results = []
    t_all = time.monotonic()

    for idx, entry in enumerate(run_entries):
        safe_id = re.sub(r"[^A-Za-z0-9_.-]+", "_", entry["id"])
        log_path = log_dir / f"{safe_id}.log"
        itf_out_path = (export_itf_dir / f"{safe_id}.itf.json") if export_itf_dir is not None else None
        port = args.base_port + idx
        quint_exec = shutil.which(args.quint_bin) or args.quint_bin
        cmd = build_command(entry, repo_root, quint_exec, tlc_config_path, port, out_itf_path=itf_out_path)
        fingerprint = compute_resume_fingerprint(
            entry, cmd, repo_root, tlc_config_sha256, git_head
        )

        if args.resume and log_path.is_file():
            existing = log_path.read_text(encoding="utf-8", errors="replace")
            resumed = parse_resumable_log(existing, entry["id"], fingerprint)
            if resumed is not None:
                rc, elapsed, timed_out = resumed
                actual, states = classify_output(rc, existing, timed_out)
                match = actual == entry["expect"]
                if itf_out_path is not None and entry["backend"] == "tlc" and not itf_out_path.is_file():
                    itf_obj = parse_tlc_trace_to_itf(existing, entry, repo_root)
                    if itf_obj is not None:
                        itf_out_path.write_text(json.dumps(itf_obj, indent=2) + "\n", encoding="utf-8")
                results.append(
                    {
                        "id": entry["id"],
                        "repo": entry["repo"],
                        "backend": entry["backend"],
                        "expect": entry["expect"],
                        "actual": actual,
                        "states": states,
                        "duration": elapsed,
                        "match": match,
                        "source": entry["source"],
                        "log": str(log_path),
                    }
                )
                tag = "OK" if match else "MISMATCH"
                try:
                    print(
                        f"[{idx + 1}/{len(run_entries)}] {entry['id']}: {actual} "
                        f"(expect {entry['expect']}) states={states} {elapsed:.1f}s [{tag}] (resumed)",
                        file=sys.stderr,
                        flush=True,
                    )
                except BrokenPipeError:
                    pass
                continue

        if not dirs_ready:
            log_dir.mkdir(parents=True, exist_ok=True)
            work_dir.mkdir(parents=True, exist_ok=True)
            tmp_root.mkdir(parents=True, exist_ok=True)
            tlc_config_path = _ensure_tlc_config_file(
                tlc_existing_path, tlc_config_bytes, log_dir
            )
            dirs_ready = True
        quint_exec = shutil.which(args.quint_bin) or args.quint_bin
        cmd = build_command(entry, repo_root, quint_exec, tlc_config_path, port, out_itf_path=itf_out_path)

        entry_tmp = tmp_root / safe_id
        shutil.rmtree(entry_tmp, ignore_errors=True)
        entry_tmp.mkdir(parents=True, exist_ok=True)

        env = os.environ.copy()
        env["TMPDIR"] = str(entry_tmp)
        env["TEMP"] = str(entry_tmp)
        env["TMP"] = str(entry_tmp)
        base_jto = env.get("JAVA_TOOL_OPTIONS", "").strip()
        if not base_jto:
            base_jto = "-Xmx4g" if entry["backend"] == "tlc" else "-Xmx12g"
        base_jto = re.sub(r"-Djava\.io\.tmpdir=\S+", "", base_jto).strip()
        env["JAVA_TOOL_OPTIONS"] = f"{base_jto} -Djava.io.tmpdir={entry_tmp}".strip()

        t0 = time.monotonic()
        timed_out = False
        popen_kwargs = {
            "cwd": str(work_dir),
            "env": env,
            "stdout": subprocess.PIPE,
            "stderr": subprocess.STDOUT,
            "text": True,
            "encoding": "utf-8",
            "errors": "replace",
        }
        if os.name == "posix":
            popen_kwargs["start_new_session"] = True
        proc = subprocess.Popen(cmd, **popen_kwargs)
        try:
            try:
                out, _ = proc.communicate(timeout=args.timeout)
                rc = proc.returncode
            except subprocess.TimeoutExpired:
                timed_out = True
                if os.name == "posix":
                    try:
                        os.killpg(proc.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                else:
                    proc.kill()
                out, _ = proc.communicate()
                rc = -1
                out = (out or "") + f"\n[spec_regress] TIMEOUT after {args.timeout}s\n"
        finally:
            if os.name == "posix":
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except (ProcessLookupError, PermissionError):
                    pass
            shutil.rmtree(entry_tmp, ignore_errors=True)

        elapsed = time.monotonic() - t0
        header = (
            f"# id: {entry['id']}\n"
            f"# git_head: {git_head}\n"
            f"# fingerprint: {fingerprint}\n"
            f"# cmd: {' '.join(cmd)}\n"
            f"# rc: {rc}\n"
            f"# elapsed: {elapsed:.2f}s\n\n"
        )
        log_path.write_text(header + out, encoding="utf-8")

        if itf_out_path is not None and entry["backend"] == "tlc":
            itf_obj = parse_tlc_trace_to_itf(out, entry, repo_root)
            if itf_obj is not None:
                itf_out_path.write_text(json.dumps(itf_obj, indent=2) + "\n", encoding="utf-8")

        actual, states = classify_output(rc, out, timed_out)
        match = actual == entry["expect"]
        results.append(
            {
                "id": entry["id"],
                "repo": entry["repo"],
                "backend": entry["backend"],
                "expect": entry["expect"],
                "actual": actual,
                "states": states,
                "duration": elapsed,
                "match": match,
                "source": entry["source"],
                "log": str(log_path),
            }
        )
        tag = "OK" if match else "MISMATCH"
        try:
            print(
                f"[{idx + 1}/{len(run_entries)}] {entry['id']}: {actual} "
                f"(expect {entry['expect']}) states={states} {elapsed:.1f}s [{tag}]",
                file=sys.stderr,
                flush=True,
            )
        except BrokenPipeError:
            pass

    total_elapsed = time.monotonic() - t_all
    table = render_table(results, skipped_apalache, total_elapsed)
    sys.stdout.write(table)
    if args.summary_out:
        out_p = pathlib.Path(args.summary_out)
        out_p.parent.mkdir(parents=True, exist_ok=True)
        out_p.write_text(table, encoding="utf-8")

    mismatches = [r for r in results if not r["match"]]
    return 1 if mismatches else 0


if __name__ == "__main__":
    sys.exit(main())

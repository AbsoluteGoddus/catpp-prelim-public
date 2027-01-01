#!/usr/bin/env python3
"""Enforce the sandbox handle exemption table.

Walks code/ and include/ for every @sandbox_exempt attribute, checks that its
fully qualified type has a row in spec/environment-sandboxing.md with the same
operation list, and checks that the row names existing tests that prove the
exemption and a denial for an unlisted handle.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SPEC = ROOT / "spec" / "environment-sandboxing.md"


def strip_comments_and_strings(text):
    """Replace comments and string/char contents with spaces, keep positions."""
    out = list(text)
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n:
            if text[i + 1] == "/":
                j = i
                while j < n and text[j] != "\n":
                    out[j] = " "
                    j += 1
                i = j
                continue
            if text[i + 1] == "*":
                j = i
                while j + 1 < n and not (text[j] == "*" and text[j + 1] == "/"):
                    if text[j] != "\n":
                        out[j] = " "
                    j += 1
                if j < n:
                    out[j] = " "
                    if j + 1 < n:
                        out[j + 1] = " "
                i = j + 2
                continue
        if c == '"' or c == "'":
            quote = c
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    out[j] = " "
                    if j + 1 < n:
                        out[j + 1] = " "
                    j += 2
                    continue
                if text[j] == quote:
                    j += 1
                    break
                if text[j] != "\n":
                    out[j] = " "
                j += 1
            i = j
            continue
        i += 1
    return "".join(out)


def brace_depths(stripped):
    depths = [0] * (len(stripped) + 1)
    d = 0
    for i, c in enumerate(stripped):
        depths[i] = d
        if c == "{":
            d += 1
        elif c == "}":
            d -= 1
            if d < 0:
                d = 0
    depths[len(stripped)] = d
    return depths


def module_intervals(text, stripped, depths):
    intervals = []
    for m in re.finditer(r"\bmodule\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{", stripped):
        name = m.group(1)
        open_pos = m.end() - 1
        depth_inside = depths[open_pos] + 1
        level = 1
        j = open_pos + 1
        while j < len(stripped) and level > 0:
            if stripped[j] == "{":
                level += 1
            elif stripped[j] == "}":
                level -= 1
            j += 1
        close_pos = j - 1
        intervals.append((open_pos + 1, close_pos, depth_inside, name))
    return intervals


def parse_exempt_sources():
    attrs = []
    for base in (ROOT / "code", ROOT / "include", ROOT / "libs" / "libAether" / "0.4.0"):
        for path in sorted(base.rglob("*.xpp")):
            text = path.read_text(encoding="utf-8", errors="replace")
            if "@sandbox_exempt" not in text:
                continue
            stripped = strip_comments_and_strings(text)
            depths = brace_depths(stripped)
            modules = module_intervals(text, stripped, depths)
            for m in re.finditer(r"@sandbox_exempt\s*:\s*\[([^\]]*)\]\s*;", text):
                ops = re.findall(r'"([^"]*)"', m.group(1))
                pos = m.start()
                type_match = re.search(
                    r"\b(?:class|struct)\s+([A-Za-z_][A-Za-z0-9_]*)",
                    stripped[m.end():],
                )
                if not type_match:
                    rel = path.relative_to(ROOT).as_posix()
                    raise SystemExit(
                        f"sandbox_exempt_gate: {rel}: @sandbox_exempt is not followed by a class or struct"
                    )
                type_name = type_match.group(1)
                enclosing = []
                for start, end, depth, name in modules:
                    if start <= pos <= end:
                        enclosing.append((depth, start, name))
                enclosing.sort()
                qualified = "::".join([n for _, _, n in enclosing] + [type_name])
                attrs.append(
                    {
                        "path": path.relative_to(ROOT).as_posix(),
                        "type": qualified,
                        "ops": ops,
                    }
                )
    return attrs


def parse_table():
    text = SPEC.read_text(encoding="utf-8", errors="replace")
    marker = "#### Handle exemption table"
    idx = text.find(marker)
    if idx < 0:
        raise SystemExit("sandbox_exempt_gate: missing Handle exemption table in the spec")
    section = text[idx:]
    next_heading = re.search(r"\n#{1,4}\s", section[len(marker):])
    if next_heading:
        section = section[: len(marker) + next_heading.start()]
    rows = []
    for line in section.splitlines():
        line = line.strip()
        if not line.startswith("|"):
            continue
        parts = [p.strip() for p in line.strip("|").split("|")]
        if len(parts) < 4:
            continue
        if parts[0].lower() == "type" or set(parts[0]) <= set("-: "):
            continue
        types = re.findall(r"`([^`]+)`", parts[0])
        ops = re.findall(r"`([^`]+)`", parts[1])
        tests = re.findall(r"`([^`]+)`", parts[3])
        if not types:
            continue
        rows.append({"type": types[0], "ops": ops, "tests": tests})
    return rows


def test_dir(name):
    for base in (ROOT / "tests", ROOT / "stress" / "cases"):
        p = base / name
        if p.is_dir():
            return p
    return None


def folder_text(folder):
    chunks = []
    for p in sorted(folder.rglob("*")):
        if p.is_file() and p.suffix in (".xpp", ".md", ".txt", ".conf", ".sh") or p.name in ("cmd", "env.txt"):
            try:
                chunks.append(p.read_text(encoding="utf-8", errors="replace"))
            except OSError:
                pass
    return "\n".join(chunks)


def main():
    attrs = parse_exempt_sources()
    rows = parse_table()
    if not attrs:
        raise SystemExit("sandbox_exempt_gate: no @sandbox_exempt attributes found")
    if not rows:
        raise SystemExit("sandbox_exempt_gate: no rows in the handle exemption table")

    errors = []
    rows_by_type = {}
    for row in rows:
        rows_by_type.setdefault(row["type"], []).append(row)

    attr_types = set()
    for attr in attrs:
        attr_types.add(attr["type"])
        found = rows_by_type.get(attr["type"])
        if not found:
            errors.append(
                f"{attr['path']}: {attr['type']} has @sandbox_exempt but no table row"
            )
            continue
        if len(found) > 1:
            errors.append(f"{attr['type']} has more than one table row")
        row = found[0]
        missing_ops = [op for op in attr["ops"] if op not in row["ops"]]
        extra_ops = [op for op in row["ops"] if op not in attr["ops"]]
        if missing_ops or extra_ops:
            errors.append(
                f"{attr['type']}: attribute ops {sorted(attr['ops'])} do not match table ops {sorted(row['ops'])}"
            )

    for row in rows:
        if row["type"] not in attr_types:
            errors.append(
                f"table row {row['type']} has no @sandbox_exempt attribute in code/ or include/"
            )
        if not row["tests"]:
            errors.append(f"table row {row['type']} names no test")
            continue
        short = row["type"].split("::")[-1]
        has_exempt_proof = False
        has_denial_proof = False
        for name in row["tests"]:
            folder = test_dir(name)
            if folder is None:
                errors.append(f"table row {row['type']} names missing test {name}")
                continue
            text = folder_text(folder)
            low = name.lower()
            if short in text or row["type"] in text:
                has_exempt_proof = True
            if (
                "unlisted" in low
                or "deny" in low
                or "R1024" in text
                or "not allowed in a sandbox" in text
                or "denied" in text
            ):
                has_denial_proof = True
        if not has_exempt_proof:
            errors.append(
                f"table row {row['type']} has no named test that exercises the exempt type"
            )
        if not has_denial_proof:
            errors.append(
                f"table row {row['type']} has no named test that proves an unlisted handle is denied"
            )

    if errors:
        for err in errors:
            print(f"sandbox_exempt_gate: FAIL: {err}", file=sys.stderr)
        return 1
    print(f"sandbox_exempt_gate: ok ({len(attrs)} attribute, {len(rows)} row)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

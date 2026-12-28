#!/usr/bin/env python3
"""Timing report: each query on the showcase and a generated 5,000-line file,
cold (no cache) and warm (cache present). Prints a markdown table and writes
build/analysis-cache/timings.json."""
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT / "build" / "xpp-analysis.exe"
SHOWCASE = Path("E:/Dev/Catpp-try/showcase/xpp-showcase.xpp")
GEN_LINES = 5000


def gen_5000(path):
    lines = []
    lines.append("// Generated 5,000-line X++ file for analysis timings.")
    lines.append("pub module gen {")
    lines.append("    /** Global limit. */")
    lines.append("    pub i32 LIMIT = 10;")
    lines.append("    /** Helper applied by every function. */")
    lines.append("    pub i32 twice(i32 v) {")
    lines.append("        return v * 2;")
    lines.append("    };")
    for i in range(200):
        lines.append(f"    /** Record {i}. */")
        lines.append(f"    pub struct Rec{i} {{")
        lines.append("        public:")
        lines.append("        i32 value;")
        lines.append("        i32 other;")
        lines.append("    };")
    i = 0
    while True:
        block = [
            f"    /** Function {i} adds twice its sum. */",
            f"    pub i32 fn_{i}(i32 a, i32 b) {{",
            "        let s = a + b;",
            "        let t = twice(s);",
            "        return t + a;",
            "    };",
            "",
        ]
        # Keep room for the closing brace and a few lines.
        if len(lines) + len(block) + 1 > GEN_LINES - 1:
            break
        lines.extend(block)
        i += 1
    while len(lines) < GEN_LINES - 1:
        lines.append("    // padding comment line")
    assert len(lines) == GEN_LINES - 1, len(lines)
    lines.append("};")
    assert len(lines) == GEN_LINES
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return i


def run(args, timeout=120):
    t0 = time.perf_counter()
    p = subprocess.run([str(BIN)] + [str(a) for a in args], capture_output=True,
                       text=True, encoding="utf-8", errors="replace", timeout=timeout)
    ms = (time.perf_counter() - t0) * 1000.0
    return p, ms


def parse_query_ms(stderr):
    m = re.search(r"\[timing\] \S+ ([0-9.]+) ms", stderr)
    return float(m.group(1)) if m else None


def sym_loc(target_root, cache, file, name, kind=None):
    p, _ = run(["--root", target_root, "--cache", cache, "ws", name, "--limit", "50"])
    assert p.returncode == 0, p.stderr
    d = json.loads(p.stdout)
    for s in d["symbols"]:
        if s["qualified_name"] == name or s["name"] == name:
            if kind is None or s["kind"] == kind:
                return s["location"]["line"], s["location"]["column"], s
    # fall back to the first hit
    s = d["symbols"][0]
    return s["location"]["line"], s["location"]["column"], s


def bench_target(label, root, file, cache, decl_name, call_name, member_name, ws_query):
    out = []
    dline, dcol, _ = sym_loc(root, cache, file, decl_name)
    cline, ccol, _ = sym_loc(root, cache, file, call_name)
    # file selector: relative base name works through find_doc suffix match
    base = Path(file).name

    queries = [
        ("decl", ["decl", base, str(dline), str(dcol)], "decl"),
        ("refs", ["refs", base, str(dline), str(dcol)], "refs"),
        ("symbols", ["symbols", base], "symbols"),
        ("ws", ["ws", ws_query], "ws"),
        ("callers", ["callers", base, str(cline), str(ccol)], "callers"),
        ("callees", ["callees", base, str(cline), str(ccol)], "callees"),
        ("members", ["members", member_name], "members"),
        ("includers", ["includers", base], "includers"),
    ]
    for qname, qargs, cmd in queries:
        # cold: remove the cache so indexing runs from scratch
        if cache.exists():
            cache.unlink()
        pc, wall_c = run(["--root", root, "--cache", cache, "--timing"] + qargs)
        assert pc.returncode == 0, (qname, pc.stdout, pc.stderr)
        q_c = parse_query_ms(pc.stderr)
        # warm: cache is now present
        pw, wall_w = run(["--root", root, "--cache", cache, "--timing"] + qargs)
        assert pw.returncode == 0, (qname, pw.stdout, pw.stderr)
        q_w = parse_query_ms(pw.stderr)
        out.append({"target": label, "query": qname, "cold_ms": round(wall_c, 3),
                    "cold_query_ms": q_c, "warm_ms": round(wall_w, 3), "warm_query_ms": q_w})

    # index: cold reparse vs warm cache
    if cache.exists():
        cache.unlink()
    p, wall_c = run(["--root", root, "--cache", cache, "--reindex", "--json", "index"])
    assert p.returncode == 0, p.stderr
    st_c = json.loads(p.stdout)
    p, wall_w = run(["--root", root, "--cache", cache, "--json", "index"])
    assert p.returncode == 0, p.stderr
    st_w = json.loads(p.stdout)
    out.append({"target": label, "query": "index", "cold_ms": round(wall_c, 3),
                "cold_query_ms": st_c["timings_ms"]["total"],
                "warm_ms": round(wall_w, 3), "warm_query_ms": st_w["timings_ms"]["total"],
                "cold_files": st_c["files"], "cold_symbols": st_c["symbols"],
                "cold_refs": st_c["references"], "warm_reused": st_w["reused"]})

    # format: no index involved
    p, wall_c = run(["format", file])
    assert p.returncode == 0, p.stderr
    p, wall_w = run(["format", file])
    assert p.returncode == 0, p.stderr
    out.append({"target": label, "query": "format", "cold_ms": round(wall_c, 3),
                "cold_query_ms": None, "warm_ms": round(wall_w, 3), "warm_query_ms": None})
    return out


def main():
    if not BIN.exists():
        print(f"binary not built: {BIN}", file=sys.stderr)
        return 1
    if not SHOWCASE.exists():
        print(f"showcase file not found: {SHOWCASE}", file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory(prefix="xpp-analysis-timing-") as td:
        td = Path(td)
        gen_dir = td / "generated"
        gen_dir.mkdir()
        gen_file = gen_dir / "generated5000.xpp"
        nfun = gen_5000(gen_file)
        nlines = len(gen_file.read_text(encoding="utf-8").splitlines())
        assert nlines == GEN_LINES, nlines
        print(f"generated {gen_file} ({nlines} lines, {nfun} functions)")

        cache_show = td / "cache-showcase.json"
        cache_gen = td / "cache-gen.json"
        rows = []
        rows += bench_target("showcase", Path("E:/Dev/Catpp-try/showcase"), SHOWCASE,
                             cache_show, "markup::GlyphSpan", "markup::double_kib", "GlyphSpan", "glyph")
        rows += bench_target("generated5000", gen_dir, gen_file, cache_gen,
                             "gen::fn_10", "gen::fn_10", "Rec0", "fn_10")

    # print table
    def f(v):
        return "-" if v is None else f"{v:.3f}"

    print()
    print("| Target | Query | Cold wall ms | Cold query ms | Warm wall ms | Warm query ms |")
    print("|---|---|---:|---:|---:|---:|")
    for r in rows:
        print(f"| {r['target']} | {r['query']} | {f(r['cold_ms'])} | {f(r['cold_query_ms'])} | {f(r['warm_ms'])} | {f(r['warm_query_ms'])} |")
    print()
    for r in rows:
        if r["query"] == "index":
            print(f"{r['target']}: files={r.get('cold_files')} symbols={r.get('cold_symbols')} refs={r.get('cold_refs')} warm_reused={r.get('warm_reused')}")
    out_dir = ROOT / "build" / "analysis-cache"
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "timings.json").write_text(json.dumps(rows, indent=2), encoding="utf-8")
    print(f"saved {out_dir / 'timings.json'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

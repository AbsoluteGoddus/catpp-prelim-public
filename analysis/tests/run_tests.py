#!/usr/bin/env python3
"""Tests for the X++ analysis engine, queries and formatter."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT / "build" / "xpp-analysis.exe"
FIX = Path("analysis/tests/fixtures")
FMT_IN = Path("analysis/tests/fixtures_fmt/input.xpp")


def run(args, cwd=None, stdin_text=None, timeout=60):
    p = subprocess.run(
        [str(BIN)] + [str(a) for a in args],
        cwd=str(cwd or ROOT),
        input=stdin_text,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
    )
    return p


def run_json(args, cwd=None):
    p = run(args, cwd=cwd)
    assert p.returncode == 0, f"exit {p.returncode}: {p.stdout}\n{p.stderr}"
    return json.loads(p.stdout)


def by_name(symbols, name):
    for s in symbols:
        if s["name"] == name or s["qualified_name"] == name:
            return s
    raise AssertionError(f"symbol {name} not found")


def test_index_symbols(tmp):
    cache = tmp / "index.json"
    args = ["--root", FIX, "--cache", cache, "--json", "--reindex", "index"]
    stats = run_json(args)
    assert stats["files"] == 3, stats
    assert stats["reused"] == 0 and stats["parsed"] == 3, stats
    assert stats["symbols"] > 20 and stats["references"] > 20, stats
    assert stats["syntax_errors"] == 0, stats
    assert cache.exists() and json.loads(cache.read_text(encoding="utf-8"))["version"] == 1

    base = run_json(["--root", FIX, "--cache", cache, "symbols", "lib/base.xpp"])["symbols"]
    kinds = {s["kind"] for s in base}
    for k in ("module", "struct", "field", "method", "enum", "enum_member", "trait",
              "global", "macro", "type_alias", "extension", "extend", "type_param"):
        assert k in kinds, f"missing kind {k}: {sorted(kinds)}"

    point = by_name(base, "base::Point")
    assert point["kind"] == "struct" and point["scope"] == "base"
    assert point["doc"] == "A point in 2D.", point["doc"]
    assert point["signature"].startswith("struct Point")
    assert point["location"]["line"] >= 1 and point["full_range"]["end"]["offset"] > point["location"]["start"]

    xfield = by_name(base, "base::Point::x")
    assert xfield["kind"] == "field" and xfield["scope"] == "base::Point"
    sum_method = by_name(base, "base::Point::sum")
    assert sum_method["kind"] == "method" and sum_method["doc"] == "Returns the sum of coordinates."
    assert sum_method["scope"] == "base::Point" and "sum()" in sum_method["signature"]

    red = by_name(base, "base::Color::Red")
    assert red["kind"] == "enum_member" and red["scope"] == "base::Color"

    shape = by_name(base, "base::Shape")
    assert shape["kind"] == "trait"

    limit = by_name(base, "base::BASE_LIMIT")
    assert limit["kind"] == "global" and limit["doc"] == "Documented constant."

    twice = by_name(base, "base::twice")
    assert twice["kind"] == "macro" and twice["doc"] == "Scale helper macro."

    alias = by_name(base, "base::Handler")
    assert alias["kind"] == "type_alias"

    dist = by_name(base, "base::Distance")
    assert dist["kind"] == "extension"
    assert by_name(base, "base::Distance::offset")["kind"] == "method"

    box = by_name(base, "base::Box")
    assert box["kind"] == "struct" and box["template"] is True
    tparam = by_name(base, "base::Box::T")
    assert tparam["kind"] == "type_param" and tparam["scope"] == "base::Box"

    ext = by_name(base, "base::extend Point")
    assert ext["kind"] == "extend" and "extend Point by Distance" == ext["signature"]

    util = run_json(["--root", FIX, "--cache", cache, "symbols", "lib/util.xpp"])["symbols"]
    add = by_name(util, "util::add")
    assert add["kind"] == "function" and add["scope"] == "util"
    assert add["signature"] == "pub i32 add(i32 a, i32 b)" and add["doc"] == "Sum two numbers."
    total = by_name(util, "util::total")
    assert total["signature"].startswith("pub i32 total(i32 v)")

    app = run_json(["--root", FIX, "--cache", cache, "symbols", "app/app.xpp"])["symbols"]
    assert by_name(app, "app::run")["kind"] == "function"
    assert by_name(app, "app::other")["kind"] == "function"


def test_queries_cli(tmp):
    cache = tmp / "q.json"
    common = ["--root", FIX, "--cache", cache]
    p = run(common + ["--reindex", "index"])
    assert p.returncode == 0, p.stderr

    # declaration at a call site (1-based line/column)
    d = run_json(common + ["decl", "lib/util.xpp", "12", "17"])
    assert d["qualified_name"] == "util::add" and d["kind"] == "function", d

    # references: declaration + read call
    r = run_json(common + ["refs", "lib/util.xpp", "4", "13"])
    assert r["symbol"]["qualified_name"] == "util::add"
    flags = {(x["flag"], x["location"]["line"], x["location"]["column"]) for x in r["references"]}
    assert ("declaration", 4, 13) in flags and ("read", 12, 17) in flags, flags

    # write flag on assignment, read and declaration for BASE_LIMIT
    w = run_json(common + ["refs", "lib/util.xpp", "14", "9"])
    assert w["symbol"]["qualified_name"] == "base::BASE_LIMIT", w
    wflags = {x["flag"] for x in w["references"]}
    assert {"declaration", "read", "write"} <= wflags, wflags

    # callers / callees
    c = run_json(common + ["callers", "lib/util.xpp", "12", "17"])
    assert any(x["symbol"]["qualified_name"] == "util::total" for x in c["callers"]), c
    ce = run_json(common + ["callees", "lib/util.xpp", "9", "13"])
    assert ce["symbol"]["qualified_name"] == "util::total"
    callee_names = {x["symbol"]["qualified_name"] for x in ce["callees"]}
    assert "util::add" in callee_names and "base::twice" in callee_names, callee_names

    # document symbols
    doc = run_json(common + ["symbols", "lib/base.xpp"])
    assert doc["file"].endswith("base.xpp")
    assert any(s["qualified_name"] == "base::Point" for s in doc["symbols"])

    # workspace symbols: fuzzy on name and namespace
    ws = run_json(common + ["ws", "pnt"])
    names = [s["qualified_name"] for s in ws["symbols"]]
    assert "base::Point" in names[:5], names
    ws2 = run_json(common + ["ws", "util::tot"])
    names2 = [s["qualified_name"] for s in ws2["symbols"]]
    assert "util::total" in names2[:5], names2
    ws3 = run_json(common + ["ws", "po", "--kind", "struct"])
    assert any(s["qualified_name"] == "base::Point" and s["kind"] == "struct" for s in ws3["symbols"])
    assert all(s["kind"] == "struct" for s in ws3["symbols"])

    # members and extensions
    mem = run_json(common + ["members", "Point"])
    assert mem["type"]["qualified_name"] == "base::Point"
    mnames = {m["name"] for m in mem["members"]}
    assert {"x", "y", "sum"} <= mnames, mnames
    assert any(e["kind"] == "extend" and e["extension"] == "Distance" for e in mem["extensions"]), mem["extensions"]
    assert any(e["kind"] == "extension_type" and e["extension"]["qualified_name"] == "base::Distance" for e in mem["extensions"])
    mem2 = run_json(common + ["members", "lib/base.xpp", "3", "16"])
    assert mem2["type"]["qualified_name"] == "base::Point"
    mem3 = run_json(common + ["members", "Box"])
    assert "T" in {m["name"] for m in mem3["members"]}

    # includers
    inc = run_json(common + ["includers", "lib/base.xpp"])
    files = {x["location"]["file"].replace("\\", "/") for x in inc["includers"]}
    assert any(f.endswith("lib/util.xpp") for f in files), files
    assert any(f.endswith("app/app.xpp") for f in files), files
    inc2 = run_json(common + ["includers", "lib/util.xpp"])
    files2 = {x["location"]["file"].replace("\\", "/") for x in inc2["includers"]}
    assert any(f.endswith("app/app.xpp") for f in files2), files2

    # --timing prints a timing line to stderr
    pt = run(common + ["--timing", "decl", "lib/util.xpp", "12", "17"])
    assert pt.returncode == 0
    assert "[timing] decl " in pt.stderr and " ms" in pt.stderr, pt.stderr

    # missing position returns null symbol rather than crashing
    miss = run_json(common + ["decl", "lib/util.xpp", "1", "1"])
    assert miss is None, miss


def test_cache_warm_and_incremental(tmp):
    work = tmp / "proj"
    shutil.copytree(ROOT / FIX, work)
    (work / "solo.xpp").write_text("pub module solo {\n    pub i32 alone() { return 7; };\n};\n", encoding="utf-8")
    cache = tmp / "cache.json"
    common = ["--root", work, "--cache", cache]

    cold = run_json(common + ["--reindex", "--json", "index"])
    assert cold["files"] == 4 and cold["reused"] == 0 and cold["parsed"] == 4, cold
    assert cache.exists()

    warm = run_json(common + ["--json", "index"])
    assert warm["files"] == 4 and warm["reused"] == 4 and warm["parsed"] == 0, warm
    assert warm["reparsed_files"] == [], warm
    assert warm["symbols"] == cold["symbols"] and warm["references"] == cold["references"]

    # Change one unrelated file: only that file is reparsed.
    solo = work / "solo.xpp"
    solo.write_text("pub module solo {\n    pub i32 alone() { return 7; };\n    /** New symbol. */\n    pub i32 fresh() { return 8; };\n};\n", encoding="utf-8")
    inc1 = run_json(common + ["--json", "index"])
    assert inc1["reused"] == 3 and inc1["parsed"] == 1, inc1
    rep = [p.replace("\\", "/").split("/")[-1] for p in inc1["reparsed_files"]]
    assert rep == ["solo.xpp"], rep
    ws = run_json(common + ["ws", "fresh"])
    assert any(s["qualified_name"] == "solo::fresh" for s in ws["symbols"])

    # Change base.xpp: base and its include dependents (util, app) are reparsed; solo is not.
    base = work / "lib" / "base.xpp"
    base.write_text(base.read_text(encoding="utf-8").replace("pub i32 BASE_LIMIT = 10;", "pub i32 BASE_LIMIT = 12;\n    /** Added global. */\n    pub i32 ADDED = 5;"), encoding="utf-8")
    inc2 = run_json(common + ["--json", "index"])
    rep2 = sorted(p.replace("\\", "/").split("/")[-1] for p in inc2["reparsed_files"])
    assert rep2 == ["app.xpp", "base.xpp", "util.xpp"], rep2
    assert inc2["reused"] == 1 and inc2["parsed"] == 3, inc2
    ws2 = run_json(common + ["ws", "ADDED"])
    assert any(s["qualified_name"] == "base::ADDED" for s in ws2["symbols"])


def test_rpc(tmp):
    cache = tmp / "rpc.json"
    util_path = FIX / "lib" / "util.xpp"
    util_text = util_path.read_text(encoding="utf-8")
    new_text = util_text.replace("pub i32 add(i32 a, i32 b) {", "pub i32 added2(i32 a, i32 b) {").replace("add(p.sum()", "added2(p.sum()")
    fmt_input = FMT_IN.read_text(encoding="utf-8")
    reqs = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "id": 2, "method": "documentSymbols", "params": {"file": str(FIX / "lib" / "base.xpp")}},
        {"jsonrpc": "2.0", "id": 3, "method": "declaration", "params": {"file": str(util_path), "line": 11, "character": 16}},
        {"jsonrpc": "2.0", "id": 4, "method": "workspaceSymbols", "params": {"query": "pnt", "limit": 10}},
        {"jsonrpc": "2.0", "id": 5, "method": "members", "params": {"name": "Point"}},
        {"jsonrpc": "2.0", "id": 6, "method": "format", "params": {"path": "x.xpp", "text": fmt_input}},
        {"jsonrpc": "2.0", "id": 7, "method": "didChange", "params": {"file": str(util_path), "text": new_text}},
        {"jsonrpc": "2.0", "id": 8, "method": "workspaceSymbols", "params": {"query": "added2"}},
        {"jsonrpc": "2.0", "id": 9, "method": "shutdown", "params": {}},
        {"jsonrpc": "2.0", "id": 10, "method": "exit", "params": {}},
    ]
    stdin_text = "\n".join(json.dumps(r) for r in reqs) + "\n"
    p = run(["--root", FIX, "--cache", cache, "rpc"], stdin_text=stdin_text)
    assert p.returncode == 0, p.stderr
    lines = [ln for ln in p.stdout.splitlines() if ln.strip()]
    assert len(lines) == 9, (len(lines), p.stdout)
    resp = {}
    for ln in lines:
        o = json.loads(ln)
        assert o["jsonrpc"] == "2.0"
        resp[o["id"]] = o
    assert resp[1]["result"]["serverInfo"]["name"] == "xpp-analysis"
    syms = resp[2]["result"]["symbols"]
    assert any(s["qualified_name"] == "base::Point" for s in syms)
    assert resp[3]["result"]["qualified_name"] == "util::add"
    assert any(s["qualified_name"] == "base::Point" for s in resp[4]["result"]["symbols"])
    assert resp[5]["result"]["type"]["qualified_name"] == "base::Point"
    fmt = resp[6]["result"]
    assert fmt["changed"] is True
    assert resp[7]["result"]["ok"] is True
    assert any(s["qualified_name"] == "util::added2" for s in resp[8]["result"]["symbols"]), resp[8]
    assert resp[9]["result"] is None

    # second format over RPC is stable (changed false)
    fmt2_req = {"jsonrpc": "2.0", "id": 1, "method": "format", "params": {"text": fmt["text"]}}
    p2 = run(["--root", FIX, "--cache", cache, "rpc"],
             stdin_text=json.dumps(fmt2_req) + "\n" + json.dumps({"jsonrpc": "2.0", "method": "exit"}) + "\n")
    o2 = json.loads(p2.stdout.splitlines()[0])
    assert o2["result"]["changed"] is False and o2["result"]["text"] == fmt["text"], o2

    # unknown method gives a JSON-RPC error, malformed line gives parse error
    bad = [
        {"jsonrpc": "2.0", "id": 1, "method": "noSuchMethod", "params": {}},
        {"jsonrpc": "2.0", "id": 2, "method": "declaration", "params": {"file": "missing.xpp", "line": 0, "character": 0}},
    ]
    p3 = run(["--root", FIX, "--cache", cache, "rpc"],
             stdin_text="not json\n" + "\n".join(json.dumps(r) for r in bad) + "\n")
    errs = [json.loads(ln) for ln in p3.stdout.splitlines() if ln.strip()]
    assert errs[0]["error"]["code"] == -32700, errs
    assert errs[1]["error"]["code"] == -32601, errs
    assert errs[2]["error"]["code"] == -32602, errs


def test_formatter(tmp):
    src = FMT_IN.read_text(encoding="utf-8")
    p = run(["format", FMT_IN])
    assert p.returncode == 0, p.stderr
    out = p.stdout
    assert run(["format", FMT_IN]).returncode == 0
    # file unchanged by plain format
    assert FMT_IN.read_text(encoding="utf-8") == src

    # preserved verbatim
    assert '#include "keep.h"' in out.splitlines(), out
    assert '"a  +  b"' in out, out
    assert "    // a comment" in out.splitlines(), out
    assert " * # Test" in out, out
    assert "/**" in out and " */" in out, out

    # spacing, braces, indentation, one declaration per line
    assert "pub module fmt {" in out
    assert "    pub i32 add(i32 a, i32 b) {" in out
    assert "        return a + b;" in out
    assert "    };" in out
    assert "        if (c) {" in out
    assert "        } else {" in out
    assert "            return x;" in out
    assert "pub enum Mode {" in out
    assert "        A,\n        B\n" in out, out
    assert "pub u32 long_call(u32 alpha, u32 beta, u32 gamma, u32 delta) {" in out
    assert 'return "a  +  b";' in out
    # wrapping at 100 columns with continuation indent
    lines = out.splitlines()
    assert all(len(ln) <= 100 for ln in lines), [ln for ln in lines if len(ln) > 100]
    wrapped = [ln for ln in lines if "delta);" in ln and ln.startswith("            ")]
    assert wrapped, out

    # idempotence: formatting twice changes nothing
    f1 = tmp / "f1.xpp"
    f2 = tmp / "f2.xpp"
    f1.write_text(out, encoding="utf-8")
    p2 = run(["format", f1])
    assert p2.returncode == 0 and p2.stdout == out, "formatter is not idempotent"
    f2.write_text(out, encoding="utf-8")
    p3 = run(["format", "--in-place", f2])
    assert p3.returncode == 0 and p3.stdout == ""
    assert f2.read_text(encoding="utf-8") == out

    # CRLF input produces same LF output
    crlf = tmp / "crlf.xpp"
    crlf.write_text(out.replace("\n", "\r\n"), encoding="utf-8")
    pc = run(["format", crlf])
    assert pc.returncode == 0 and pc.stdout == out

    # already formatted showcase-style doc comment stays exact
    doc_in = "/**\n * # Test\n */\npub module m {\n/** Doc. */\ncomptime let max(i32 a,i32 b){return emit { i32 r = a; }; };\n};\n"
    pd = run(["--root", FIX, "rpc"], stdin_text=json.dumps({"jsonrpc": "2.0", "id": 1, "method": "format", "params": {"text": doc_in}}) + "\n")
    res = json.loads(pd.stdout.splitlines()[0])["result"]
    t = res["text"]
    assert "/**\n * # Test\n */\n" in t, t
    assert "comptime let max(i32 a, i32 b) {" in t, t
    assert "return emit { i32 r = a; };" in t, t


def test_export_reexport(tmp):
    root = tmp / "exp"
    root.mkdir()
    (root / "a.xpp").write_text(
        "export module libAether {\n"
        "    @static_root: true;\n"
        "    pub module memory {\n"
        "        pub module c {\n"
        "            pub i32 seven() { return 7; };\n"
        "            i32 secret() { return 9; };\n"
        "        };\n"
        "    };\n"
        "};\n",
        encoding="utf-8",
    )
    (root / "b.xpp").write_text(
        "export module lib {\n"
        "    @static_root: true;\n"
        "    export libAether::memory;\n"
        "};\n",
        encoding="utf-8",
    )
    main_text = (
        '@static_include: ["a.xpp", "b.xpp"];\n'
        "i32 main() {\n"
        "    return lib::memory::c::seven();\n"
        "};\n"
    )
    (root / "main.xpp").write_text(main_text, encoding="utf-8")
    cache = tmp / "exp-cache.json"
    stats = run_json(["--root", root, "--cache", cache, "--reindex", "--json", "index"])
    assert stats["files"] == 3 and stats["syntax_errors"] == 0, stats
    decl = run_json(["--root", root, "--cache", cache, "decl", "main.xpp", "3", "32"])
    assert decl["qualified_name"] == "libAether::memory::c::seven", decl
    assert decl["public"] is True, decl
    # Cache keeps export edges and resolves the same after a reload.
    stats2 = run_json(["--root", root, "--cache", cache, "--json", "index"])
    assert stats2["reused"] == 3 and stats2["parsed"] == 0, stats2
    decl2 = run_json(["--root", root, "--cache", cache, "decl", "main.xpp", "3", "32"])
    assert decl2["qualified_name"] == "libAether::memory::c::seven", decl2
    # A private item does not resolve through the export.
    main_priv = main_text.replace("seven", "secret")
    (root / "main.xpp").write_text(main_priv, encoding="utf-8")
    run_json(["--root", root, "--cache", cache, "--json", "index"])
    priv = run(["--root", root, "--cache", cache, "decl", "main.xpp", "3", "32"])
    assert priv.returncode == 0 and priv.stdout.strip() == "null", priv.stdout


def test_block_traits_and_comptime_types(tmp):
    root = tmp / "ct"
    root.mkdir()
    ct_text = (
        "comptime type GetFirstType<Ts: type[]>() { return Ts[0]; };\n"
        "enum AllocatorError { OutOfMemory };\n"
        "pub extension AllocatorExt {\n"
        "    public {\n"
        "        required {\n"
        "            comptime type PtrT();\n"
        "            Result<PtrT, AllocatorError> allocate(usize amount);\n"
        "            Result<PtrT(), AllocatorError> allocate_old(usize amount);\n"
        "        };\n"
        "        provided { Result<PtrT, AllocatorError> alloc_impl(usize amount) { Result<PtrT, AllocatorError> r; return r; }; };\n"
        "        defined { i32 own() { return 1; }; };\n"
        "    };\n"
        "};\n"
        "struct Holder { GetFirstType<u32, f64> value; };\n"
    )
    (root / "ct.xpp").write_text(ct_text, encoding="utf-8")
    (root / "main.xpp").write_text('@static_include: ["ct.xpp"];\ni32 use() { Holder h; return 0; };\n', encoding="utf-8")
    cache = tmp / "ct-cache.json"
    stats = run_json(["--root", root, "--cache", cache, "--reindex", "--json", "index"])
    assert stats["syntax_errors"] == 0, stats
    syms = run_json(["--root", root, "--cache", cache, "symbols", "ct.xpp"])["symbols"]
    names = {s["name"] for s in syms}
    for want in ("GetFirstType", "PtrT", "allocate", "allocate_old", "alloc_impl", "own", "value"):
        assert want in names, (want, names)
    # Bare and legacy `()` uses resolve to the comptime type declaration.
    for needle in ("PtrT,", "PtrT()"):
        idx = ct_text.index(needle)
        line = ct_text.count("\n", 0, idx) + 1
        col = idx - ct_text.rfind("\n", 0, idx)
        decl = run_json(["--root", root, "--cache", cache, "decl", "ct.xpp", str(line), str(col)])
        assert decl and decl["qualified_name"] == "AllocatorExt::PtrT", (needle, decl)
    # Type-returning comptime function without `()` resolves in a type position.
    idx = ct_text.index("GetFirstType<u32, f64>")
    line = ct_text.count("\n", 0, idx) + 1
    col = idx - ct_text.rfind("\n", 0, idx)
    decl = run_json(["--root", root, "--cache", cache, "decl", "ct.xpp", str(line), str(col)])
    assert decl and decl["qualified_name"] == "GetFirstType", decl
    mem = run_json(["--root", root, "--cache", cache, "members", "GetFirstType<u32, f64>"])
    assert mem["type"] and mem["type"]["qualified_name"] == "GetFirstType", mem
    # Formatter keeps block traits without colons.
    fmt = run(["--root", root, "format", str(root / "ct.xpp")])
    assert fmt.returncode == 0, fmt.stderr
    out = fmt.stdout
    for kw in ("public {", "required {", "provided {", "defined {"):
        assert kw in out, (kw, out)
    assert "public:" not in out and "require:" not in out, out


def main():
    if not BIN.exists():
        print(f"binary not built: {BIN}", file=sys.stderr)
        return 1
    tests = [
        test_index_symbols,
        test_queries_cli,
        test_cache_warm_and_incremental,
        test_rpc,
        test_formatter,
        test_export_reexport,
        test_block_traits_and_comptime_types,
    ]
    failed = 0
    for t in tests:
        try:
            with tempfile.TemporaryDirectory(prefix="xpp-analysis-test-") as td:
                t(Path(td))
            print(f"PASS {t.__name__}")
        except Exception as e:
            failed += 1
            print(f"FAIL {t.__name__}: {e}")
            import traceback
            traceback.print_exc()
    print(f"\n{len(tests) - failed}/{len(tests)} tests passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

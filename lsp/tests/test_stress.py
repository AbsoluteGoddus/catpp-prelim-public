#!/usr/bin/env python3
"""Stress regressions: real compiler source, very large file, deep nesting.

Each case drives the server over stdio like LSP4IJ: open the document, ask for
the open-time features, and require a valid response plus a clean shutdown.
"""
import time
from test_lsp import Client, EXE, ROOT


def open_session(text, uri):
    c = Client()
    c.request("initialize", {
        "rootUri": "file:///nonexistent-workspace",
        "capabilities": {},
    })
    c.notify("initialized", {})
    c.notify("textDocument/didOpen", {
        "textDocument": {
            "uri": uri,
            "languageId": "xpp",
            "version": 1,
            "text": text,
        }
    })
    c.wait_notification("textDocument/publishDiagnostics")
    return c


def timed(c, method, params, limit=10.0):
    start = time.monotonic()
    result, _ = c.request(method, params)
    elapsed = time.monotonic() - start
    assert elapsed < limit, f"{method} took {elapsed:.2f}s"
    return result


def finish(c):
    shutdown, _ = c.request("shutdown", {})
    assert shutdown is None
    c.notify("exit", {})
    rc = c.proc.wait(timeout=5)
    err = c.proc.stderr.read().decode("utf-8", "replace")
    assert rc == 0, rc
    assert err == "", f"unexpected stderr: {err!r}"


def check_features(c, uri, expect_symbols):
    params = {"textDocument": {"uri": uri}}
    symbols = timed(c, "textDocument/documentSymbol", params)
    assert isinstance(symbols, list) and len(symbols) > 0, "empty symbols"
    if expect_symbols is not None:
        assert len(symbols) <= expect_symbols
    tokens = timed(c, "textDocument/semanticTokens/full", params)
    data = tokens["data"]
    assert data and len(data) % 5 == 0, "bad semantic token data"
    folding = timed(c, "textDocument/foldingRange", params)
    assert isinstance(folding, list)
    report = timed(c, "textDocument/diagnostic", params)
    assert report["kind"] == "full"


def test_real_compiler_source():
    src = ROOT / "code" / "v0" / "generators" / "aetherc" / "overloads.xpp"
    text = src.read_text(encoding="utf-8")
    assert len(text) > 150000, len(text)
    uri = src.as_uri()
    c = open_session(text, uri)
    try:
        check_features(c, uri, None)
        finish(c)
    except Exception:
        c.proc.kill()
        raise


def test_large_synthetic_source():
    fn = "u32 f%06d(u32 a, u32 b) { u32 x = a + b; return x * 2; };\n"
    text = "".join(fn % i for i in range(36000))
    assert len(text) > 2000000, len(text)
    uri = "file:///tmp/xpp_lsp_stress_large.xpp"
    c = open_session(text, uri)
    try:
        check_features(c, uri, 20000)
        finish(c)
    except Exception:
        c.proc.kill()
        raise


def test_deeply_nested_expression():
    text = "let x = " + "(" * 100000 + "1" + ")" * 100000 + ";\ni32 main() { return 0; };\n"
    uri = "file:///tmp/xpp_lsp_stress_deep.xpp"
    c = open_session(text, uri)
    try:
        check_features(c, uri, None)
        finish(c)
    except Exception:
        c.proc.kill()
        raise


def main():
    if not EXE.exists():
        raise SystemExit(f"missing {EXE}; run bash lsp/build.sh first")
    test_real_compiler_source()
    test_large_synthetic_source()
    test_deeply_nested_expression()
    print("PASS lsp stress")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

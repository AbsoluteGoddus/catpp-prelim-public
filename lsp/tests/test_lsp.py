#!/usr/bin/env python3
"""Scripted JSON-RPC client for the X++ language server.

This is a test client only. It starts build/xpp-lsp.exe over pipes, sends LSP
messages, checks framing and features, and makes sure stdout has only protocol
messages.
"""
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "build" / "xpp-lsp.exe"
FIXTURE_DIR = Path(__file__).resolve().parent / "fixtures"
FIXTURE = FIXTURE_DIR / "fixture.xpp"


class Client:
    def __init__(self):
        self.proc = subprocess.Popen(
            [str(EXE)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        self.next_id = 1

    def send_raw(self, data):
        self.proc.stdin.write(data)
        self.proc.stdin.flush()

    def send(self, obj):
        body = json.dumps(obj, separators=(",", ":")).encode("utf-8")
        header = f"Content-Length: {len(body)}\r\n\r\n".encode("ascii")
        self.send_raw(header + body)

    def read(self):
        headers = {}
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("server closed stdout")
            if line in (b"\r\n", b"\n"):
                break
            key, _, value = line.decode("ascii").partition(":")
            headers[key.strip().lower()] = value.strip()
        if "content-length" not in headers:
            raise RuntimeError(f"missing Content-Length, got {headers!r}")
        n = int(headers["content-length"])
        body = b""
        while len(body) < n:
            part = self.proc.stdout.read(n - len(body))
            if not part:
                raise RuntimeError("short body")
            body += part
        return json.loads(body.decode("utf-8"))

    def request(self, method, params, timeout_note=""):
        rid = self.next_id
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": rid, "method": method, "params": params})
        notes = []
        while True:
            msg = self.read()
            if msg.get("id") == rid:
                if "error" in msg:
                    raise AssertionError(f"{method} error: {msg['error']} {timeout_note}")
                return msg.get("result"), notes
            notes.append(msg)

    def notify(self, method, params):
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def wait_notification(self, method):
        while True:
            msg = self.read()
            if msg.get("method") == method:
                return msg.get("params", {})

    def close(self):
        try:
            self.notify("exit", {})
        except Exception:
            pass
        try:
            self.proc.stdin.close()
        except Exception:
            pass
        self.proc.wait(timeout=5)
        err = self.proc.stderr.read().decode("utf-8", "replace")
        return err


def byte_pos(text, needle, occurrence=0, offset=0):
    idx = -1
    start = 0
    for _ in range(occurrence + 1):
        idx = text.find(needle, start)
        if idx < 0:
            raise AssertionError(f"needle not found: {needle!r}")
        start = idx + 1
    off = idx + offset
    line = text[:off].count("\n")
    col = len(text[text.rfind("\n", 0, off) + 1:off].encode("utf-16-le")) // 2
    return {"line": line, "character": col}


def offset_at(text, pos):
    lines = text.split("\n")
    line = pos["line"]
    if line >= len(lines):
        return len(text)
    prefix = sum(len(ln) + 1 for ln in lines[:line])
    rest = lines[line]
    units = pos["character"]
    used = 0
    idx = 0
    for ch in rest:
        if used >= units:
            break
        used += len(ch.encode("utf-16-le")) // 2
        idx += 1
    return prefix + idx


def apply_text_edits(text, edits):
    for ed in sorted(edits, key=lambda e: (e["range"]["start"]["line"], e["range"]["start"]["character"]), reverse=True):
        a = offset_at(text, ed["range"]["start"])
        b = offset_at(text, ed["range"]["end"])
        text = text[:a] + ed["newText"] + text[b:]
    return text


def decode_sem(data):
    out = []
    line = 0
    col = 0
    prev_end = (-1, -1)
    for i in range(0, len(data), 5):
        dl, dc, length, typ, mods = data[i:i + 5]
        if dl:
            line += dl
            col = dc
        else:
            col += dc
        assert (line, col) >= prev_end, (out[-2:], (line, col))
        out.append((line, col, length, typ, mods))
        prev_end = (line, col + length)
    return out


def flatten_symbols(syms):
    out = []
    for s in syms:
        out.append(s)
        out.extend(flatten_symbols(s.get("children", [])))
    return out


def test_block_trait_body_completion(c):
    src = (
        "export module kwTraitBody {\n"
        "    @static_root: true;\n"
        "    pub extension E {\n"
        "        \n"
        "    };\n"
        "};\n"
    )
    uri = "file:///tmp/xpp_kw_block_trait_body.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
    c.wait_notification("textDocument/publishDiagnostics")
    comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": uri}, "position": {"line": 3, "character": 8}})
    labels = {it["label"] for it in comp["items"]}
    for kw in ("public", "required", "provided", "defined", "comptime", "export"):
        assert kw in labels, (kw, labels)
    for old in ("require", "provide", "define"):
        assert old not in labels, (old, labels)
    c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
    c.wait_notification("textDocument/publishDiagnostics")


def test_old_colon_form_no_keyword_completion(c):
    src = (
        "export module kwOldColon {\n"
        "    @static_root: true;\n"
        "    pub extension E {\n"
        "        require:\n"
        "            i32 need();\n"
        "    };\n"
        "    pub struct S {\n"
        "        public:\n"
        "            u32 x;\n"
        "    };\n"
        "};\n"
    )
    uri = "file:///tmp/xpp_kw_old_colon.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
    c.wait_notification("textDocument/publishDiagnostics")
    for needle in ("require:", "public:"):
        pos = byte_pos(src, needle, 0, len(needle))
        comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": uri}, "position": pos})
        kw_items = [it for it in comp["items"] if it.get("kind") == 14]
        assert not kw_items, (needle, kw_items)
    c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
    c.wait_notification("textDocument/publishDiagnostics")


LIB_PROJECT = Path(__file__).resolve().parent / "lib_project"


def start_client_root(root):
    c = Client()
    root_uri = Path(root).resolve().as_uri()
    c.request("initialize", {
        "processId": os.getpid(),
        "rootUri": root_uri,
        "workspaceFolders": [{"uri": root_uri, "name": Path(root).name}],
        "capabilities": {},
    })
    c.notify("initialized", {})
    return c


def start_library_client():
    return start_client_root(LIB_PROJECT)


def stop_library_client(c):
    shutdown, _ = c.request("shutdown", {})
    assert shutdown is None
    c.notify("exit", {})
    rc = c.proc.wait(timeout=5)
    err = c.proc.stderr.read().decode("utf-8", "replace")
    assert rc == 0, rc
    assert err == "", f"unexpected stderr: {err!r}"


def test_library_include_resolution():
    main_path = LIB_PROJECT / "main.xpp"
    src = main_path.read_text(encoding="utf-8")
    uri = main_path.as_uri()
    c = start_library_client()
    try:
        c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
        diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        assert not diag, diag
        demo_pos = byte_pos(src, '"@demo"', 0, 2)
        defs, _ = c.request("textDocument/definition", {"textDocument": {"uri": uri}, "position": demo_pos})
        assert defs and defs[0]["uri"].endswith("/libs/demo/1.0.0/lib/demo.xpp"), defs
        part_pos = byte_pos(src, '"@demo:Part"', 0, 2)
        part_defs, _ = c.request("textDocument/definition", {"textDocument": {"uri": uri}, "position": part_pos})
        assert part_defs and part_defs[0]["uri"].endswith("/libs/demo/1.0.0/Part/Part.xpp"), part_defs
        route_pos = byte_pos(src, '"@routed"', 0, 2)
        route_defs, _ = c.request("textDocument/definition", {"textDocument": {"uri": uri}, "position": route_pos})
        assert route_defs and route_defs[0]["uri"].endswith("/libs/routed/1.0.0/routed/entry.xpp"), route_defs
        links, _ = c.request("textDocument/documentLink", {"textDocument": {"uri": uri}})
        targets = {lk["target"] for lk in links}
        for suffix in ("/libs/demo/1.0.0/lib/demo.xpp", "/libs/demo/1.0.0/Part/Part.xpp", "/libs/routed/1.0.0/routed/entry.xpp"):
            assert any(t.endswith(suffix) for t in targets), (suffix, targets)
        hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": uri}, "position": demo_pos})
        assert hov and hov["contents"]["kind"] == "markdown", hov
        assert "libs/demo/1.0.0/lib/demo.xpp" in hov["contents"]["value"], hov
        c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
        c.wait_notification("textDocument/publishDiagnostics")
        stop_library_client(c)
    except Exception:
        c.proc.kill()
        raise


def test_library_missing_pin_e3008():
    path = LIB_PROJECT / "unpinned.xpp"
    src = path.read_text(encoding="utf-8")
    uri = path.as_uri()
    c = start_library_client()
    try:
        c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
        diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        errs = [d for d in diag if d.get("code") == "E3008"]
        assert errs, diag
        assert errs[0]["range"]["start"]["line"] == 0, errs
        c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
        c.wait_notification("textDocument/publishDiagnostics")
        stop_library_client(c)
    except Exception:
        c.proc.kill()
        raise


def test_formatting_parity_and_edges():
    import subprocess, tempfile
    c = start_library_client()
    try:
        bad = (
            "pub module fmt_parity {\n"
            "// \U0001F600 multibyte comment\n"
            "pub u32 f(){return 1;};\n"
            "};\n"
        )
        uri = "file:///tmp/xpp_fmt_parity.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": bad}})
        c.wait_notification("textDocument/publishDiagnostics")
        with tempfile.TemporaryDirectory() as td:
            fp = Path(td) / "fmt_parity.xpp"
            fp.write_text(bad, encoding="utf-8")
            cli = subprocess.run([str(ROOT / "build" / "catpp.exe"), "fmt", str(fp)], capture_output=True)
            assert cli.returncode == 0, cli.stderr
            want = cli.stdout.decode("utf-8").replace("\r\n", "\n")
        edits, _ = c.request("textDocument/formatting", {"textDocument": {"uri": uri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert edits and len(edits) == 1, edits
        assert edits[0]["newText"] == want, (edits[0]["newText"], want)
        # End position is UTF-16 based after the emoji line.
        assert edits[0]["range"]["start"] == {"line": 0, "character": 0}, edits[0]["range"]
        lines = bad.split("\n")
        assert edits[0]["range"]["end"] == {"line": len(lines) - 1, "character": 0}, edits[0]["range"]
        # Formatting conversion operators keeps valid tokens and is idempotent.
        conv = (
            "safe {\n"
            "pub enum struct Flag {\n"
            "On { };\n"
            "Off { };\n"
            "pub implicit operator bool(){return this == Flag::On;};\n"
            "};\n"
            "};\n"
        )
        curi = "file:///tmp/xpp_fmt_conv.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": curi, "languageId": "xpp", "version": 1, "text": conv}})
        c.wait_notification("textDocument/publishDiagnostics")
        ced, _ = c.request("textDocument/formatting", {"textDocument": {"uri": curi}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert ced and "operator bool()" in ced[0]["newText"], ced
        cout = ced[0]["newText"]
        c.notify("textDocument/didOpen", {"textDocument": {"uri": "file:///tmp/xpp_fmt_conv2.xpp", "languageId": "xpp", "version": 1, "text": cout}})
        c.wait_notification("textDocument/publishDiagnostics")
        ced2, _ = c.request("textDocument/formatting", {"textDocument": {"uri": "file:///tmp/xpp_fmt_conv2.xpp"}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert ced2 == [], ced2
        c.notify("textDocument/didClose", {"textDocument": {"uri": curi}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": "file:///tmp/xpp_fmt_conv2.xpp"}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Range formatting changes only the selected function.
        two = (
            "pub module range_two {\n"
            "pub u32 first(){\n"
            "return 1;\n"
            "};\n"
            "pub u32 second(){\n"
            "return 2;\n"
            "};\n"
            "};\n"
        )
        turi = "file:///tmp/xpp_fmt_two.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": turi, "languageId": "xpp", "version": 1, "text": two}})
        c.wait_notification("textDocument/publishDiagnostics")
        red, _ = c.request("textDocument/rangeFormatting", {
            "textDocument": {"uri": turi},
            "range": {"start": {"line": 1, "character": 0}, "end": {"line": 3, "character": 2}},
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert red and len(red) == 1, red
        assert red[0]["range"]["start"] == {"line": 1, "character": 0}, red[0]
        assert red[0]["range"]["end"]["line"] <= 4, red[0]
        changed = apply_text_edits(two, red)
        assert "pub module range_two {\n" in changed, changed
        assert "pub u32 second(){\nreturn 2;\n};\n" in changed, changed
        assert "    pub u32 first() {" in changed, changed
        c.notify("textDocument/didClose", {"textDocument": {"uri": turi}})
        c.wait_notification("textDocument/publishDiagnostics")

        # On-type newline formatting: after { and after a statement.
        block = "pub module m {\n\n};\n"
        buri = "file:///tmp/xpp_on_type_block.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": buri, "languageId": "xpp", "version": 1, "text": block}})
        c.wait_notification("textDocument/publishDiagnostics")
        oed, _ = c.request("textDocument/onTypeFormatting", {
            "textDocument": {"uri": buri}, "position": {"line": 1, "character": 0}, "ch": "\n",
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert oed and len(oed) == 1 and oed[0]["newText"] == "    ", oed
        assert oed[0]["range"] == {"start": {"line": 1, "character": 0}, "end": {"line": 1, "character": 0}}, oed[0]
        # Incomplete function after `{` still gets one indent level.
        inc = "u32 f() {\n\n"
        iuri = "file:///tmp/xpp_on_type_incomplete.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": iuri, "languageId": "xpp", "version": 1, "text": inc}})
        c.wait_notification("textDocument/publishDiagnostics")
        ied, _ = c.request("textDocument/onTypeFormatting", {
            "textDocument": {"uri": iuri}, "position": {"line": 1, "character": 0}, "ch": "\n",
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert ied and ied[0]["newText"] == "    ", ied
        # After a statement keeps the block indent; tabs follow insertSpaces=false.
        stmt = "u32 f() {\n    return 1;\n\n};\n"
        suri = "file:///tmp/xpp_on_type_stmt.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": suri, "languageId": "xpp", "version": 1, "text": stmt}})
        c.wait_notification("textDocument/publishDiagnostics")
        ted, _ = c.request("textDocument/onTypeFormatting", {
            "textDocument": {"uri": suri}, "position": {"line": 2, "character": 0}, "ch": "\n",
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert ted and ted[0]["newText"] == "    ", ted
        tabed, _ = c.request("textDocument/onTypeFormatting", {
            "textDocument": {"uri": suri}, "position": {"line": 2, "character": 0}, "ch": "\n",
            "options": {"tabSize": 4, "insertSpaces": False},
        })
        assert tabed and tabed[0]["newText"] == "\t", tabed
        # Nested block newline: one deeper level, closing brace stays outer.
        nested = "u32 f() {\n    if ok {\n\n    };\n};\n"
        nuri = "file:///tmp/xpp_on_type_nested.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": nuri, "languageId": "xpp", "version": 1, "text": nested}})
        c.wait_notification("textDocument/publishDiagnostics")
        ned, _ = c.request("textDocument/onTypeFormatting", {
            "textDocument": {"uri": nuri}, "position": {"line": 2, "character": 0}, "ch": "\n",
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert ned and ned[0]["newText"] == "        ", ned
        assert ned[0]["range"] == {"start": {"line": 2, "character": 0}, "end": {"line": 2, "character": 0}}, ned[0]
        c.notify("textDocument/didClose", {"textDocument": {"uri": nuri}})
        c.wait_notification("textDocument/publishDiagnostics")
        # An unfinished file with diagnostics still formats.
        partial = "u32 f() {\nreturn 1;\n"
        puri = "file:///tmp/xpp_fmt_partial.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": puri, "languageId": "xpp", "version": 1, "text": partial}})
        pdiag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        assert pdiag, pdiag
        ped, _ = c.request("textDocument/formatting", {"textDocument": {"uri": puri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert ped and len(ped) == 1 and "    return 1;" in ped[0]["newText"], ped
        c.notify("textDocument/didClose", {"textDocument": {"uri": puri}})
        c.wait_notification("textDocument/publishDiagnostics")
        # Windows CRLF input keeps CRLF in edits and ranges stay UTF-16 line based.
        crlf = "pub module crlf_m {\r\npub u32 f(){\r\nreturn 1;\r\n};\r\n};\r\n"
        curi2 = "file:///tmp/xpp_fmt_crlf.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": curi2, "languageId": "xpp", "version": 1, "text": crlf}})
        c.wait_notification("textDocument/publishDiagnostics")
        ced2, _ = c.request("textDocument/formatting", {"textDocument": {"uri": curi2}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert ced2 and len(ced2) == 1, ced2
        assert ced2[0]["newText"] == "pub module crlf_m {\r\n    pub u32 f() {\r\n        return 1;\r\n    };\r\n};\r\n", ced2[0]
        assert ced2[0]["range"]["end"] == {"line": 5, "character": 0}, ced2[0]
        cred, _ = c.request("textDocument/rangeFormatting", {"textDocument": {"uri": curi2}, "range": {"start": {"line": 1, "character": 0}, "end": {"line": 3, "character": 2}}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert cred and len(cred) == 1 and "\r\n" in cred[0]["newText"], cred
        assert "\n\n" not in cred[0]["newText"], cred
        c.notify("textDocument/didClose", {"textDocument": {"uri": curi2}})
        c.wait_notification("textDocument/publishDiagnostics")
        # willSaveWaitUntil returns the same whole-document formatting edits.
        wsv, _ = c.request("textDocument/willSaveWaitUntil", {"textDocument": {"uri": uri}, "reason": 1})
        assert wsv and len(wsv) == 1 and wsv[0]["newText"] == want, wsv
        c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": buri}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": iuri}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": suri}})
        c.wait_notification("textDocument/publishDiagnostics")
        stop_library_client(c)
    except Exception:
        c.proc.kill()
        raise


def test_amendments_lsp_features():
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        for name in ("Result.xpp", "Option.xpp"):
            src = (ROOT / "libs" / "libAether" / "0.4.0" / "TL" / name).read_text(encoding="utf-8")
            (td / name).write_text(src, encoding="utf-8")
        main_src = '''@static_include: ["Result.xpp", "Option.xpp"];
@force_parse: true;

#packed
pub struct Header {
    u8 tag;
    u32 length;
};

#test("named", ["dep"])
pub bool is_ready(u32 n) { return n > 0u32; };

safe {
    pub enum struct Flag {
        On { };
        Off { };
        pub implicit operator bool() { return this == Flag::On; };
    };
    pub struct Counter {
        i32 v;
        pub Counter(i32 x) { this.v = x; };
        pub i32 get() { return this.v; };
    };
};

pub struct Plain {
    pub u32 x;
    pub bool flag;
};

struct Box<T: type> {
    T val;
    T get() where { T != bool } { return this.val; };
};

pub i32 inline_test(u32 x) {
    let y = 1u32;
    if x == 0 { return 0; }
    if (x == 1) y = 2u32;
    if x == 2 return 3;
    if (x == 3) { return 4; } else return 5;
    return i32(y);
};

pub u32 traps_test(u32 x) {
    if x == 0 { trap("zero"); };
    assert(x > 0u32, "positive");
    if x == 2 { todo("later"); };
    if x == 3 { unreachable("never"); };
    return x;
};

i32 contract_fn(i32 value) {
    \u00a71 start: { value >= 0; };
    \u00a71 end: { #res == value + 1; };
    return value + 1;
};

pub u32 use_result() {
    let r = Result<u32, u32>::Value { .val = 1u32 };
    if r { let v = r.val; return r.value() + v; };
    return 0u32;
};

pub u32 use_option() {
    let o = Option<u32>::Value { .val = 2u32 };
    if o { return o.value(); };
    return 0u32;
};

pub u32 use_plain() {
    let p = Plain { .x = 1u32, .flag = true };
    return p.x;
};

pub u32 use_this() {
    Counter c = Counter(3);
    return u32(c.get());
};

pub u32 use_box() {
    Box<u32> b = Box<u32> { .val = 1u32 };
    return b.get();
};

pub u32 use_new_forms(u32 kind) {
    defer { kind = kind + 1u32; };
    discard { let k = kind; };
    let block_value = { if kind == 0u32 { return 1u32; }; return kind; };
    return block_value;
};
'''
        main_path = td / "main.xpp"
        main_path.write_text(main_src, encoding="utf-8")
        app_src = '''@name: "amend_demo";
@version: "1.0.0";
@entry: "main.xpp";
@deps: [
    { "libAether", "0.4.0", "https://example.invalid/aether.git", "abc123" },
];
pub i32 main() { return 0; };
'''
        app_path = td / "app.xpp"
        app_path.write_text(app_src, encoding="utf-8")
        c = start_client_root(td)
        try:
            uri = main_path.as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": main_src}})
            diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
            assert not diag, diag

            def hover_at(needle, off):
                pos = byte_pos(main_src, needle, 0, off)
                hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": uri}, "position": pos})
                assert hov, (needle, off)
                return hov["contents"]["value"]

            def completion_at(needle, off):
                pos = byte_pos(main_src, needle, 0, off)
                comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": uri}, "position": pos})
                return {it["label"]: it for it in comp["items"]}

            # Result/Option names, fields and methods resolve through let inference.
            labels = completion_at("r.value", 2)
            for want in ("val", "value", "err", "error", "Value", "Error"):
                assert want in labels, (want, sorted(labels))
            labels = completion_at("o.value", 2)
            for want in ("val", "value", "Value", "Empty"):
                assert want in labels, (want, sorted(labels))
            assert "Result" in hover_at("Result<u32, u32>::Value", 1)
            assert "Option" in hover_at("Option<u32>::Value", 1)
            assert "variant" in hover_at("Result<u32, u32>::Value", 19).lower()
            assert "variant" in hover_at("Option<u32>::Value", 14).lower()
            assert "val" in hover_at("r.val", 2) or "field" in hover_at("r.val", 2).lower()
            assert "value" in hover_at("r.value", 2)
            assert "keyword" in hover_at("implicit operator bool", 10).lower()
            # Safe block declarations carry the safe flag into hover signatures.
            assert "safe" in hover_at("value()", 0).lower()
            assert "safe" in hover_at("get() { return this.v;", 0).lower()

            # this is a reference and member access works through it.
            assert "this" in hover_at("this.v", 1).lower()
            labels = completion_at("this.v", 5)
            assert "v" in labels and "get" in labels, sorted(labels)
            labels = completion_at("c.get", 2)
            assert "get" in labels, sorted(labels)
            assert "get" in hover_at("c.get", 2)

            # let inference drives member completion and hover on plain structs.
            labels = completion_at("p.x", 2)
            assert "x" in labels and "flag" in labels, sorted(labels)
            assert "Plain" in hover_at("p = Plain", 0)

            # Inline if, defer, discard, block values and @force_parse parse cleanly.
            assert "keyword" in hover_at("if x == 0", 1).lower()
            assert "keyword" in hover_at("defer {", 1).lower()
            assert "keyword" in hover_at("discard {", 1).lower()

            # Conditional where members are indexed and where is a keyword.
            assert "where" in hover_at("where { T != bool }", 1).lower()
            labels = completion_at("b.get", 2)
            assert "get" in labels and "val" in labels, sorted(labels)
            assert "get" in hover_at("b.get", 2)
            kw = completion_at("let y = 1u32;", 4)
            for want in ("where", "safe", "defer"):
                assert want in kw, (want, sorted(kw))

            # Item hints hover and complete in # context.
            assert "item hint" in hover_at("#packed", 2).lower()
            assert "item hint" in hover_at("#test(", 2).lower()
            assert "contract" in hover_at("#res", 2).lower()
            hints = completion_at("#test(", 3)
            assert "#test" in hints, sorted(hints)

            # Core traps hover and complete as Aether::Core functions.
            for needle in ("trap(\"zero\")", "assert(", "todo(", "unreachable("):
                assert "Aether::Core" in hover_at(needle, 1), needle
            assert "trap" in completion_at("trap(\"zero\")", 2)

            # Document symbols still include the new safe and hint declarations.
            syms, _ = c.request("textDocument/documentSymbol", {"textDocument": {"uri": uri}})
            names = {s["name"] for s in flatten_symbols(syms)}
            for want in ("Header", "is_ready", "Flag", "Counter", "Plain", "Box"):
                assert want in names, (want, sorted(names))

            # Project @entry/@deps metadata validates for app.xpp.
            app_uri = app_path.as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": app_uri, "languageId": "xpp", "version": 1, "text": app_src}})
            app_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
            assert not [d for d in app_diag if d.get("code") == "E3008"], app_diag
            c.notify("textDocument/didClose", {"textDocument": {"uri": app_uri}})
            c.wait_notification("textDocument/publishDiagnostics")
            bad_app = '@name: "bad";\n@version: "1.0.0";\n@entry: 123;\n@deps: ["only"];\npub i32 main() { return 0; };\n'
            bad_uri = (td / "bad" / "app.xpp").as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": bad_uri, "languageId": "xpp", "version": 1, "text": bad_app}})
            bad_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
            errors = [d for d in bad_diag if d.get("code") == "E3008"]
            assert len(errors) >= 2, bad_diag
            lines = {d["range"]["start"]["line"] for d in errors}
            assert 2 in lines and 3 in lines, errors
            c.notify("textDocument/didClose", {"textDocument": {"uri": bad_uri}})
            c.wait_notification("textDocument/publishDiagnostics")

            c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
            c.wait_notification("textDocument/publishDiagnostics")
            stop_library_client(c)
        except Exception:
            c.proc.kill()
            raise


def test_compiler_diagnostics():
    import shutil
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        # Result.xpp includes ../v0/alloc.xpp, so copy the small tree it needs.
        for rel in ("TL/Result.xpp", "v0/alloc.xpp", "csupport.h"):
            dst = td / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / "libs" / "libAether" / "0.4.0" / rel, dst)
        c = start_client_root(td)
        try:
            def check_one(name, src):
                p = td / name
                p.write_text(src, encoding="utf-8")
                uri = p.as_uri()
                c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
                diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
                report, _ = c.request("textDocument/diagnostic", {"textDocument": {"uri": uri}})
                assert report["kind"] == "full" and report["items"] == diag, (diag, report)
                c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
                c.wait_notification("textDocument/publishDiagnostics")
                return diag

            # Non-bool condition: one compiler E4014 at the condition range.
            nonbool = (
                "i32 main() {\n"
                "    let x = 1;\n"
                "    if x { return 1; };\n"
                "    return 0;\n"
                "};\n"
            )
            diag = check_one("nonbool.xpp", nonbool)
            assert len(diag) == 1, diag
            d = diag[0]
            assert d["code"] == "E4014" and d["severity"] == 1, d
            assert "condition must be `bool`" in d["message"], d
            at = byte_pos(nonbool, "x { return", 0, 0)
            assert d["range"]["start"] == at, d
            assert d["range"]["end"] == {"line": at["line"], "character": at["character"] + 1}, d

            # Valid file: no diagnostics.
            valid = (
                "i32 main() {\n"
                "    let x = 1;\n"
                "    if x > 0 { return 1; };\n"
                "    return 0;\n"
                "};\n"
            )
            assert check_one("valid.xpp", valid) == []

            # Unfinished file: parse diagnostics only, no semantic E4014.
            unfinished = "i32 main() {\n    let x = 1;\n    if x { return 1; };\n    return 0;\n"
            diag = check_one("unfinished.xpp", unfinished)
            assert diag, diag
            assert not any(d.get("code") == "E4014" for d in diag), diag
            assert all(d.get("code", "").startswith(("E1", "E2")) for d in diag), diag

            # Result narrowing error E4042 from the shared compiler check.
            narrow = (
                '@static_include: ["TL/Result.xpp"];\n'
                "enum struct E { Bad { u32 code; }; };\n"
                "Result<u32, E> make_bad() { return Error(E::Bad { .code = 1u32 }); };\n"
                "i32 main() {\n"
                "    Result<u32, E> r = make_bad();\n"
                "    u32 x = r.val;\n"
                "    return i32(x);\n"
                "};\n"
            )
            diag = check_one("narrow.xpp", narrow)
            errs = [d for d in diag if d.get("code") == "E4042"]
            assert len(errs) == 1, diag
            assert "read without narrowing" in errs[0]["message"], errs[0]
            assert errs[0]["range"]["start"] == byte_pos(narrow, "r.val", 0, 0), errs[0]
            assert errs[0]["range"]["end"] == byte_pos(narrow, "r.val", 0, 5), errs[0]

            # Ownership error E4042 after move.
            moved = (
                "class Box {\npublic:\n    u32 x;\n    ~Box() { };\n};\n"
                "extend Box by Moveable;\n"
                "i32 main() {\n"
                "    Box a = Box { .x = 1u32 };\n"
                "    Box b = move(a);\n"
                "    if b.x != 1u32 { return 1; };\n"
                "    if a.x != 0u32 { return 2; };\n"
                "    return 0;\n"
                "};\n"
            )
            diag = check_one("moved.xpp", moved)
            errs = [d for d in diag if d.get("code") == "E4042" and "after it was moved" in d.get("message", "")]
            assert len(errs) == 1, diag
            assert errs[0]["range"]["start"] == byte_pos(moved, "a.x", 0, 0), errs[0]

            # Conversion error from an explicit-only conversion operator.
            conv = (
                "struct Box {\n"
                "    u32 v;\n"
                "    explicit operator bool() { return this.v != 0; };\n"
                "};\n"
                "i32 main() {\n"
                "    Box b = Box { .v = 3 };\n"
                "    bool ok = b;\n"
                "    return 0;\n"
                "};\n"
            )
            diag = check_one("conv.xpp", conv)
            assert any(d.get("severity") == 1 for d in diag), diag

            # Contract prover warning keeps compiler severity and message.
            contract = (
                "i32 need_pos(i32 x) {\n"
                "    \u00a71 start: { x > 0i32; };\n"
                "    return x;\n"
                "};\n"
                "i32 main() { return need_pos(0); };\n"
            )
            diag = check_one("contract.xpp", contract)
            warn = [d for d in diag if d.get("code") == "xpp-unproven-clause"]
            assert len(warn) == 1 and warn[0]["severity"] == 2, diag
            assert "clause \u00a71 (start) in function `need_pos` is not proven" in warn[0]["message"], warn[0]

            # Lazy #test metadata: unknown precondition and cyclic precondition.
            unknown = (
                '#test("x", ["nope"])\n'
                "void t() { };\n"
                "i32 main() { return 0; };\n"
            )
            diag = check_one("test_unknown.xpp", unknown)
            errs = [d for d in diag if "unknown precondition" in d.get("message", "")]
            assert len(errs) == 1 and errs[0]["severity"] == 1, diag
            assert errs[0]["range"]["start"] == {"line": 0, "character": 0}, errs[0]

            cycle = (
                '#test("c1", ["c2"])\n'
                "void c1() { };\n"
                '#test("c2", ["c1"])\n'
                "void c2() { };\n"
                "i32 main() { return 0; };\n"
            )
            diag = check_one("test_cycle.xpp", cycle)
            errs = [d for d in diag if d.get("message") == "cyclic test precondition"]
            assert len(errs) == 1 and errs[0]["severity"] == 1, diag

            stop_library_client(c)
        except Exception:
            c.proc.kill()
            raise


def test_doc_comment_formatting(c):
    src = (
        "pub module docfmt {\n"
        "/**\n"
        "  * First.\n"
        "  * Second.\n"
        "*/\n"
        "pub u32 a() { return 1; };\n"
        "/** Single line. */\n"
        "pub u32 b() { return 2; };\n"
        "/**bad one line*/\n"
        "pub u32 c() { return 3; };\n"
        "/**\n"
        "  no star form\n"
        "*/\n"
        "pub u32 d() { return 4; };\n"
        "/// line comment\n"
        "// normal comment\n"
        "pub u32 e() { return 5; };\n"
        "};\n"
    )
    uri = "file:///tmp/xpp_doc_comment_fmt.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
    c.wait_notification("textDocument/publishDiagnostics")
    edits, _ = c.request("textDocument/formatting", {"textDocument": {"uri": uri}, "options": {"tabSize": 4, "insertSpaces": True}})
    assert edits and len(edits) == 1, edits
    out = edits[0]["newText"]
    want_a = (
        "    /**\n"
        "     * First.\n"
        "     * Second.\n"
        "     */\n"
        "    pub u32 a() {\n"
        "        return 1;\n"
        "    };\n"
    )
    assert want_a in out, out
    assert "    /** Single line. */\n" in out, out
    assert (
        "    /**\n"
        "     * bad one line\n"
        "     */\n"
        "    pub u32 c() {\n"
    ) in out, out
    assert (
        "    /**\n"
        "     * no star form\n"
        "     */\n"
        "    pub u32 d() {\n"
    ) in out, out
    assert "    /// line comment\n    // normal comment\n" in out, out
    # Formatting the canonical output again changes nothing.
    curi = "file:///tmp/xpp_doc_comment_fmt2.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": curi, "languageId": "xpp", "version": 1, "text": out}})
    c.wait_notification("textDocument/publishDiagnostics")
    edits2, _ = c.request("textDocument/formatting", {"textDocument": {"uri": curi}, "options": {"tabSize": 4, "insertSpaces": True}})
    assert edits2 == [], edits2
    c.notify("textDocument/didClose", {"textDocument": {"uri": curi}})
    c.wait_notification("textDocument/publishDiagnostics")
    # On-type Enter inside a doc comment starts the new line with ` * `.
    doc_src = "u32 f() {\n    /**\n\n    */\n};\n"
    duri = "file:///tmp/xpp_doc_on_type.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": duri, "languageId": "xpp", "version": 1, "text": doc_src}})
    c.wait_notification("textDocument/publishDiagnostics")
    oed, _ = c.request("textDocument/onTypeFormatting", {
        "textDocument": {"uri": duri}, "position": {"line": 2, "character": 0}, "ch": "\n",
        "options": {"tabSize": 4, "insertSpaces": True},
    })
    assert oed and oed[0]["newText"] == "     * ", oed
    already = "u32 f() {\n    /**\n     * \n    */\n};\n"
    auri = "file:///tmp/xpp_doc_on_type2.xpp"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": auri, "languageId": "xpp", "version": 1, "text": already}})
    c.wait_notification("textDocument/publishDiagnostics")
    oed2, _ = c.request("textDocument/onTypeFormatting", {
        "textDocument": {"uri": auri}, "position": {"line": 2, "character": 0}, "ch": "\n",
        "options": {"tabSize": 4, "insertSpaces": True},
    })
    assert oed2 == [], oed2
    c.notify("textDocument/didClose", {"textDocument": {"uri": duri}})
    c.wait_notification("textDocument/publishDiagnostics")
    c.notify("textDocument/didClose", {"textDocument": {"uri": auri}})
    c.wait_notification("textDocument/publishDiagnostics")
    c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
    c.wait_notification("textDocument/publishDiagnostics")


def test_extension_doc_fallback():
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        src = (
            "/** Base type doc. */\n"
            "pub struct WithOwn {\n"
            "    pub u32 inherited;\n"
            "    /** Own member doc. */\n"
            "    pub u32 both;\n"
            "};\n"
            "pub struct NoDoc {\n"
            "    pub u32 inherited;\n"
            "    pub u32 both;\n"
            "};\n"
            "/** Extension doc for Ex. */\n"
            "pub extension Ex {\n"
            "    provided {\n"
            "        /** Extension member doc for inherited. */\n"
            "        u32 inherited() { return 1; };\n"
            "        /** Extension member doc for both. */\n"
            "        u32 both() { return 2; };\n"
            "        /** Extension-only member doc. */\n"
            "        u32 extra() { return 3; };\n"
            "    };\n"
            "};\n"
            "extend NoDoc by Ex;\n"
            "extend WithOwn by Ex;\n"
            "/** Bound extension doc. */\n"
            "pub extension Bound { provided { u32 from_bound() { return 1; }; }; };\n"
            "pub struct Bounded<T: Bound> { T v; };\n"
            "pub u32 tmpl<T: Bound>(T x) { return 0; };\n"
            "u32 use(NoDoc n, WithOwn w) {\n"
            "    return n.inherited + w.both + n.extra();\n"
            "};\n"
        )
        fp = tdp / "ext_docs.xpp"
        fp.write_text(src, encoding="utf-8")
        uri = fp.as_uri()
        c = start_client_root(tdp.as_uri())
        try:
            c.notify("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": src}})
            c.wait_notification("textDocument/publishDiagnostics")
            def hv(needle, occ=0, off=0):
                h, _ = c.request("textDocument/hover", {"textDocument": {"uri": uri}, "position": byte_pos(src, needle, occ, off)})
                assert h, (needle, occ, off)
                return h["contents"]["value"]
            assert "Extension doc for Ex." in hv("struct NoDoc", 0, 8), hv("struct NoDoc", 0, 8)
            assert "Base type doc." in hv("struct WithOwn", 0, 8), hv("struct WithOwn", 0, 8)
            assert "Extension doc for Ex." not in hv("struct WithOwn", 0, 8)
            assert "Extension member doc for inherited." in hv("n.inherited", 0, 2), hv("n.inherited", 0, 2)
            assert "Own member doc." in hv("w.both", 0, 2), hv("w.both", 0, 2)
            assert "Extension member doc for both." not in hv("w.both", 0, 2)
            assert "Extension-only member doc." in hv("n.extra()", 0, 2), hv("n.extra()", 0, 2)
            assert "Bound extension doc." in hv("struct Bounded", 0, 8), hv("struct Bounded", 0, 8)
            assert "Bound extension doc." in hv("T x", 0, 0), hv("T x", 0, 0)
            # Completion documentation uses the same fallback.
            probe = src + "\nu32 probe() { NoDoc n = NoDoc { .inherited = 0u32, .both = 0u32 }; return n.; };\n"
            c.notify("textDocument/didChange", {"textDocument": {"uri": uri, "version": 2}, "contentChanges": [{"text": probe}]})
            c.wait_notification("textDocument/publishDiagnostics")
            comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": uri}, "position": byte_pos(probe, "return n.", 0, 9)})
            items = {it["label"]: it for it in comp["items"]}
            assert "Extension member doc for inherited." in items["inherited"]["documentation"]["value"], items["inherited"]
            assert "Extension-only member doc." in items["extra"]["documentation"]["value"], items["extra"]
            probe2 = probe.replace("return n.;", "return NoD;")
            c.notify("textDocument/didChange", {"textDocument": {"uri": uri, "version": 3}, "contentChanges": [{"text": probe2}]})
            c.wait_notification("textDocument/publishDiagnostics")
            comp2, _ = c.request("textDocument/completion", {"textDocument": {"uri": uri}, "position": byte_pos(probe2, "return NoD;", 0, 10)})
            items2 = {it["label"]: it for it in comp2["items"]}
            assert "Extension doc for Ex." in items2["NoDoc"]["documentation"]["value"], items2["NoDoc"]
            c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
            c.wait_notification("textDocument/publishDiagnostics")
            c.request("shutdown", {})
            c.notify("exit", {})
            c.proc.wait(timeout=5)
        finally:
            if c.proc.poll() is None:
                c.proc.kill()


def main():
    if not EXE.exists():
        print(f"missing {EXE}; run bash lsp/build.sh first", file=sys.stderr)
        return 2
    text = FIXTURE.read_text(encoding="utf-8")
    uri = FIXTURE.as_uri()
    c = Client()
    try:
        root_uri = FIXTURE_DIR.as_uri()
        res, _ = c.request("initialize", {
            "processId": os.getpid(),
            "rootUri": root_uri,
            "workspaceFolders": [{"uri": root_uri, "name": "fixtures"}],
            "capabilities": {},
        })
        caps = res["capabilities"]
        assert caps["hoverProvider"] is True
        assert caps["definitionProvider"] is True
        assert caps["documentSymbolProvider"] is True
        assert caps["semanticTokensProvider"]["full"] is True
        assert caps["textDocumentSync"]["change"] == 2 and caps["textDocumentSync"].get("save") is True, caps["textDocumentSync"]
        assert caps["documentFormattingProvider"] is True, caps["documentFormattingProvider"]
        assert caps["documentRangeFormattingProvider"]["rangesSupport"] is True, caps["documentRangeFormattingProvider"]
        assert caps["documentOnTypeFormattingProvider"]["firstTriggerCharacter"] == "\n", caps["documentOnTypeFormattingProvider"]
        assert caps["workspace"]["workspaceFolders"]["supported"] is True, caps["workspace"]
        fops = caps["workspace"]["fileOperations"]
        for op in ("didCreate", "didRename", "didDelete", "willCreate", "willRename", "willDelete"):
            assert fops[op]["filters"][0]["pattern"]["glob"] == "**/*.xpp", (op, fops)
        c.notify("initialized", {})

        c.notify("textDocument/didOpen", {
            "textDocument": {"uri": uri, "languageId": "xpp", "version": 1, "text": text}
        })
        diag = c.wait_notification("textDocument/publishDiagnostics")
        assert diag["uri"] == uri, diag
        if diag["diagnostics"]:
            raise AssertionError(f"expected no diagnostics, got {diag['diagnostics']}")

        # Document symbols include the class, method, and function.
        syms, _ = c.request("textDocument/documentSymbol", {"textDocument": {"uri": uri}})
        names = {s["name"] for s in flatten_symbols(syms)}
        for want in ("Box", "get", "add", "main", "Ms"):
            assert want in names, (want, names)
        # Hierarchical DocumentSymbol: class members are children, ranges contain selectionRange.
        box = next(s for s in syms if s["name"] == "Box")
        assert any(ch["name"] == "get" for ch in box["children"]), box
        assert any(ch["name"] == "value" for ch in box["children"]), box
        main_sym = next(s for s in syms if s["name"] == "main")
        assert any(ch["name"] == "b" for ch in main_sym["children"]), main_sym
        for sym in flatten_symbols(syms):
            rng, sel = sym["range"], sym["selectionRange"]
            assert (sel["start"]["line"], sel["start"]["character"]) >= (rng["start"]["line"], rng["start"]["character"]), sym
            assert (sel["end"]["line"], sel["end"]["character"]) <= (rng["end"]["line"], rng["end"]["character"]), sym

        # Sticky-line chain: module -> class -> method, with member method kind.
        hier_src = (
            "module math {\n"
            "    class Calc {\n"
            "        u32 add(u32 a, u32 b) { return a + b; };\n"
            "    };\n"
            "    u32 top() { return 1; };\n"
            "};\n"
        )
        hier_uri = "file:///tmp/lsp_hier.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": hier_uri, "languageId": "xpp", "version": 1, "text": hier_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        hsyms, _ = c.request("textDocument/documentSymbol", {"textDocument": {"uri": hier_uri}})
        math = next(s for s in hsyms if s["name"] == "math")
        calc = next(s for s in math["children"] if s["name"] == "Calc")
        addm = next(s for s in calc["children"] if s["name"] == "add")
        assert addm["kind"] == 6, addm
        assert any(s["name"] == "top" for s in math["children"]), math
        assert addm["range"]["start"]["line"] == 2 and addm["selectionRange"]["start"]["character"] == 12, addm
        c.notify("textDocument/didClose", {"textDocument": {"uri": hier_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Hover on a usage of add shows detail and doc comment.
        hp = byte_pos(text, "add(b.get()", 0, 1)
        hover, _ = c.request("textDocument/hover", {
            "textDocument": {"uri": uri}, "position": hp
        })
        assert hover and "u32 add(u32 a, u32 b)" in hover["contents"]["value"], hover
        assert "Adds two numbers" in hover["contents"]["value"], hover
        assert hover["contents"]["value"] == (
            "```xpp\nu32 add(u32 a, u32 b)\n```\n\n"
            "**function** `add`\n\n"
            "Adds two numbers.\n"
        ), repr(hover["contents"]["value"])
        assert hover["range"] == {"start": {"line": hp["line"], "character": hp["character"] - 1}, "end": {"line": hp["line"], "character": hp["character"] + 2}}, hover

        # Rich hover: Doxygen block doc, markdown body, tags, symbol link,
        # type/value section, member resolution and hover range.
        rich_src = (
            "/**\n"
            " * Adds values.\n"
            " *\n"
            " * More detail:\n"
            " * - first\n"
            " * - second\n"
            " *\n"
            " * @param a first value\n"
            " * @param b second value\n"
            " * @return sum of both\n"
            " * @see Other\n"
            " */\n"
            "u32 add(u32 a, u32 b) { return a + b; };\n"
            "struct Other { u32 x; };\n"
            "u32 use(Other o) { let x = 10ms; return o.x + x; };\n"
        )
        rich_uri = "file:///tmp/lsp_rich_hover.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": rich_uri, "languageId": "xpp", "version": 1, "text": rich_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        rh, _ = c.request("textDocument/hover", {"textDocument": {"uri": rich_uri}, "position": byte_pos(rich_src, "add(u32", 0, 0)})
        rv = rh["contents"]["value"]
        assert rv.startswith("```xpp\nu32 add(u32 a, u32 b)\n```\n\n**function** `add`\n\n"), repr(rv)
        assert "Adds values.\n\nMore detail:\n- first\n- second" in rv, repr(rv)
        assert "- **`a`** - first value" in rv and "- **`b`** - second value" in rv, repr(rv)
        assert "**Returns:** sum of both" in rv, repr(rv)
        assert "**See also:** [Other](file:///tmp/lsp_rich_hover.xpp#L14:8)" in rv, repr(rv)
        lh, _ = c.request("textDocument/hover", {"textDocument": {"uri": rich_uri}, "position": byte_pos(rich_src, "let x", 0, 4)})
        assert lh["contents"]["value"] == (
            "```xpp\nlet x: i32\n```\n\n**local variable** `use::x`\n\n"
            "in function `use`\n\n---\n\n**Declared with:** let\n"
            "**Type:** `i32`\n**Size:** `4` bytes\n**Alignment:** `4` bytes\n**Padding:** `0` bytes\n"
            "**Value:** `10ms`"
        ), repr(lh["contents"]["value"])
        assert lh["range"] == {"start": byte_pos(rich_src, "let x", 0, 4), "end": {"line": lh["range"]["start"]["line"], "character": lh["range"]["start"]["character"] + 1}}, lh
        mh, _ = c.request("textDocument/hover", {"textDocument": {"uri": rich_uri}, "position": byte_pos(rich_src, "o.x", 0, 2)})
        assert mh["contents"]["value"] == (
            "```xpp\nu32 x\n```\n\n**field** `Other::x`\n\n"
            "in struct `Other`\n\n---\n\n**Type:** `u32`\n"
            "**Size:** `4` bytes\n**Alignment:** `4` bytes\n**Padding:** `0` bytes"
        ), repr(mh["contents"]["value"])
        # Padding is reported in layout metadata and kept inside the metadata block.
        pad_src = "struct Padded { u8 a; u32 b; u8 c; };\nu32 f(Padded p) { return p.b; };\n"
        pad_uri = "file:///tmp/lsp_padding_hover.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": pad_uri, "languageId": "xpp", "version": 1, "text": pad_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        ph, _ = c.request("textDocument/hover", {"textDocument": {"uri": pad_uri}, "position": byte_pos(pad_src, "Padded p", 0, 2)})
        pv = ph["contents"]["value"]
        assert "**Size:** `12` bytes" in pv and "**Alignment:** `4` bytes" in pv and "**Padding:** `6` bytes" in pv, repr(pv)
        assert pv.index("**Padding:**") < len(pv) and "```xpp" not in pv[pv.index("**Padding:**"):], repr(pv)
        # Multi-line signature stays inside one fenced code block.
        ml_src = "u32\nlong_add(\n    u32 a,\n    u32 b\n) { return a + b; };\n"
        ml_uri = "file:///tmp/lsp_multiline_hover.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": ml_uri, "languageId": "xpp", "version": 1, "text": ml_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        mlh, _ = c.request("textDocument/hover", {"textDocument": {"uri": ml_uri}, "position": byte_pos(ml_src, "long_add", 0, 1)})
        assert mlh["contents"]["value"].startswith("```xpp\n") and "long_add(u32 a, u32 b)" in mlh["contents"]["value"], mlh
        c.notify("textDocument/didClose", {"textDocument": {"uri": ml_uri}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": rich_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Completion at member access b. includes Box fields and methods.
        cp = byte_pos(text, "b.get()", 0, 2)
        comp, _ = c.request("textDocument/completion", {
            "textDocument": {"uri": uri}, "position": cp
        })
        labels = {it["label"] for it in comp["items"]}
        assert "value" in labels and "get" in labels, labels

        # Completion for a function uses a snippet.
        cp2 = byte_pos(text, "return add", 0, 7)
        comp2, _ = c.request("textDocument/completion", {
            "textDocument": {"uri": uri}, "position": cp2
        })
        add_item = next((it for it in comp2["items"] if it["label"] == "add"), None)
        assert add_item and add_item.get("insertTextFormat") == 2, add_item
        assert "${1:a}" in add_item["insertText"], add_item

        # Definition from the call site returns the declaration.
        dp = byte_pos(text, "add(b.get()", 0, 1)
        defs, _ = c.request("textDocument/definition", {
            "textDocument": {"uri": uri}, "position": dp
        })
        assert defs and defs[0]["uri"] == uri, defs

        # References include declaration and call.
        refs, _ = c.request("textDocument/references", {
            "textDocument": {"uri": uri}, "position": dp,
            "context": {"includeDeclaration": True},
        })
        assert len(refs) >= 2, refs

        # Signature help inside the add(...) call.
        sp = byte_pos(text, "add(b.get(), 1)", 0, 5)
        sig, _ = c.request("textDocument/signatureHelp", {
            "textDocument": {"uri": uri}, "position": sp
        })
        assert sig and sig["signatures"], sig
        assert sig["activeParameter"] == 0, sig

        # Workspace symbol search sees indexed symbols.
        ws, _ = c.request("workspace/symbol", {"query": "Box"})
        assert any(s["name"] == "Box" for s in ws), ws

        # Semantic tokens are non-empty and have groups of five.
        sem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": uri}})
        assert sem["data"] and len(sem["data"]) % 5 == 0, sem
        stoks = decode_sem(sem["data"])
        legend = res["capabilities"]["semanticTokensProvider"]["legend"]
        tnames = legend["tokenTypes"]
        for want_type in ("namespace", "type", "class", "struct", "enum", "enumMember", "typeParameter", "template", "trait", "function", "method", "property", "field", "parameter", "variable", "operator", "attribute", "macro", "builtinType", "this", "keyword", "string", "number", "comment", "decorator"):
            assert want_type in tnames, (want_type, tnames)
        for want_mod in ("declaration", "definition", "readonly", "static", "deprecated", "defaultLibrary", "comptime", "modification", "documentation"):
            assert want_mod in legend["tokenModifiers"], legend
        def has_tok(line, col, length, type_name, mod_bit=0, need=0):
            ti = tnames.index(type_name)
            for (l, ch, ln, typ, mods) in stoks:
                if (l, ch, ln, typ) == (line, col, length, ti) and (mods & mod_bit) == need:
                    return True
            return False
        assert has_tok(0, 0, 21, "comment", 256, 256), stoks[:3]
        assert has_tok(1, 0, 3, "builtinType", 32, 32), stoks
        assert has_tok(1, 4, 3, "function", 3, 3), stoks
        assert has_tok(1, 12, 1, "parameter", 3, 3), stoks
        assert has_tok(3, 6, 3, "class", 3, 3), stoks
        assert has_tok(4, 8, 5, "field", 3, 3), stoks
        assert has_tok(5, 8, 3, "method", 3, 3), stoks
        assert has_tok(5, 23, 4, "this", 32, 32), stoks
        assert has_tok(5, 28, 5, "field"), stoks
        assert has_tok(8, 7, 2, "struct", 3, 3), stoks
        assert has_tok(9, 17, 1, "typeParameter", 3, 3), stoks
        assert has_tok(12, 8, 1, "variable", 3, 3), stoks
        assert has_tok(12, 19, 5, "field", 128, 128), stoks
        assert has_tok(14, 17, 3, "method"), stoks
        assert has_tok(13, 8, 1, "variable", 3, 3), stoks
        # Range tokens stay a subset of full tokens.
        rsem0, _ = c.request("textDocument/semanticTokens/range", {"textDocument": {"uri": uri}, "range": {"start": {"line": 1, "character": 0}, "end": {"line": 2, "character": 0}}})
        assert 0 < len(rsem0["data"]) < len(sem["data"]), (rsem0, sem)

        # Semantic resolution across open include docs, attributes and macros.
        t_types = "struct Vec { u32 x; };\n"
        t_use = '@static_include: ["vec_types.xpp"];\nu32 use_vec(Vec v) { return v.x; };\n'
        turi = "file:///tmp/lsp_sem_types.xpp"
        uuri = "file:///tmp/lsp_sem_use.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": turi, "languageId": "xpp", "version": 1, "text": t_types}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didOpen", {"textDocument": {"uri": uuri, "languageId": "xpp", "version": 1, "text": t_use}})
        c.wait_notification("textDocument/publishDiagnostics")
        usem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": uuri}})
        utoks = decode_sem(usem["data"])
        assert any(l == 0 and ln == 14 and typ == 16 for (l, ch, ln, typ, mods) in utoks), utoks
        assert any(l == 1 and ln == 3 and typ == 3 for (l, ch, ln, typ, mods) in utoks), utoks
        assert any(l == 1 and ln == 1 and typ == 12 for (l, ch, ln, typ, mods) in utoks), utoks
        c.notify("textDocument/didClose", {"textDocument": {"uri": uuri}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didClose", {"textDocument": {"uri": turi}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Formatting uses the shared formatter with 4 spaces and a final newline.
        dirty = "u32 f() {   \nreturn 1;\n};"
        c.notify("textDocument/didOpen", {
            "textDocument": {"uri": "file:///tmp/lsp_format.xpp", "languageId": "xpp", "version": 1, "text": dirty}
        })
        c.wait_notification("textDocument/publishDiagnostics")
        edits, _ = c.request("textDocument/formatting", {
            "textDocument": {"uri": "file:///tmp/lsp_format.xpp"},
            "options": {"tabSize": 4, "insertSpaces": True},
        })
        assert edits and edits[0]["newText"] == "u32 f() {\n    return 1;\n};\n", edits
        assert edits[0]["range"] == {"start": {"line": 0, "character": 0}, "end": {"line": 2, "character": 2}}, edits[0]["range"]
        c.notify("textDocument/didOpen", {"textDocument": {"uri": "file:///tmp/lsp_format_idem.xpp", "languageId": "xpp", "version": 1, "text": edits[0]["newText"]}})
        c.wait_notification("textDocument/publishDiagnostics")
        again, _ = c.request("textDocument/formatting", {"textDocument": {"uri": "file:///tmp/lsp_format_idem.xpp"}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert again == [], again

        # Formatting options: tabSize spaces, or tabs when insertSpaces is false.
        opt_src = "u32 f() {\nreturn 1;\n};\n"
        for opts, want in (
            ({"tabSize": 2, "insertSpaces": True}, "u32 f() {\n  return 1;\n};\n"),
            ({"tabSize": 8, "insertSpaces": True}, "u32 f() {\n        return 1;\n};\n"),
            ({"tabSize": 4, "insertSpaces": False}, "u32 f() {\n\treturn 1;\n};\n"),
        ):
            ouri = "file:///tmp/lsp_fmt_opts.xpp"
            c.notify("textDocument/didOpen", {"textDocument": {"uri": ouri, "languageId": "xpp", "version": 1, "text": opt_src}})
            c.wait_notification("textDocument/publishDiagnostics")
            oed, _ = c.request("textDocument/formatting", {"textDocument": {"uri": ouri}, "options": opts})
            assert oed and oed[0]["newText"] == want, (opts, oed)
            c.notify("textDocument/didOpen", {"textDocument": {"uri": "file:///tmp/lsp_fmt_opts_idem.xpp", "languageId": "xpp", "version": 1, "text": want}})
            c.wait_notification("textDocument/publishDiagnostics")
            oagain, _ = c.request("textDocument/formatting", {"textDocument": {"uri": "file:///tmp/lsp_fmt_opts_idem.xpp"}, "options": opts})
            assert oagain == [], (opts, oagain)

        # Comments, doc comments, strings and #include lines survive exactly.
        small = (
            '#include "keep.h"\n'
            "/**\n"
            " * Doc line\n"
            " */\n"
            "pub module fmt_demo {\n"
            "// keep   spacing here\n"
            "pub u32 add(u32 a,u32 b){return a+b;};\n"
            "pub u32 text(){return \"a  +  b\";};\n"
            "};\n"
        )
        suri = "file:///tmp/lsp_fmt_small.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": suri, "languageId": "xpp", "version": 1, "text": small}})
        c.wait_notification("textDocument/publishDiagnostics")
        sed, _ = c.request("textDocument/formatting", {"textDocument": {"uri": suri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert sed and len(sed) == 1, sed
        sout = sed[0]["newText"]
        assert '#include "keep.h"' in sout.splitlines(), sout
        assert "/**\n * Doc line\n */\n" in sout, sout
        assert "    // keep   spacing here\n" in sout, sout
        assert 'return "a  +  b";' in sout, sout
        assert "    pub u32 add(u32 a, u32 b) {\n        return a + b;\n    };" in sout, sout
        c.notify("textDocument/didOpen", {"textDocument": {"uri": "file:///tmp/lsp_fmt_small_idem.xpp", "languageId": "xpp", "version": 1, "text": sout}})
        c.wait_notification("textDocument/publishDiagnostics")
        sidem, _ = c.request("textDocument/formatting", {"textDocument": {"uri": "file:///tmp/lsp_fmt_small_idem.xpp"}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert sidem == [], sidem

        # Range formatting changes only the selected lines (UTF-16 range).
        range_src = "pub module m {\n    pub u32 g() {\nreturn 2;\n    };\n};\n"
        rnguri = "file:///tmp/lsp_fmt_range.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": rnguri, "languageId": "xpp", "version": 1, "text": range_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        rng_ed, _ = c.request("textDocument/rangeFormatting", {"textDocument": {"uri": rnguri}, "range": {"start": {"line": 2, "character": 0}, "end": {"line": 2, "character": 10}}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert rng_ed and len(rng_ed) == 1, rng_ed
        assert rng_ed[0]["range"] == {"start": {"line": 2, "character": 0}, "end": {"line": 3, "character": 0}}, rng_ed[0]
        assert rng_ed[0]["newText"] == "        return 2;\n", rng_ed[0]

        # A syntax error still formats; only the syntax diagnostic is reported.
        syn_bad = "u32 broken(){\n    return 1\n};\n"
        badfuri = "file:///tmp/lsp_fmt_bad.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": badfuri, "languageId": "xpp", "version": 1, "text": syn_bad}})
        bmsg = c.wait_notification("textDocument/publishDiagnostics")
        assert bmsg["diagnostics"], bmsg
        bwhole, _ = c.request("textDocument/formatting", {"textDocument": {"uri": badfuri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert bwhole and len(bwhole) == 1, bwhole
        assert bwhole[0]["newText"] == "u32 broken() {\n    return 1\n};\n", bwhole[0]
        brange, _ = c.request("textDocument/rangeFormatting", {"textDocument": {"uri": badfuri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 2, "character": 3}}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert brange and len(brange) >= 1, brange

        # Format the showcase file: check edits, idempotence and timing.
        import time
        show_src = (Path(__file__).resolve().parent / "showcase" / "xpp-showcase.xpp").read_text(encoding="utf-8")
        show_furi = "file:///tmp/lsp_fmt_showcase.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": show_furi, "languageId": "xpp", "version": 1, "text": show_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        t0 = time.perf_counter()
        show_ed, _ = c.request("textDocument/formatting", {"textDocument": {"uri": show_furi}, "options": {"tabSize": 4, "insertSpaces": True}})
        show_ms = (time.perf_counter() - t0) * 1000.0
        assert show_ed and len(show_ed) == 1, show_ed
        show_out = show_ed[0]["newText"]
        assert show_out != show_src and len(show_out) > len(show_src), len(show_out)
        assert show_ed[0]["range"]["start"] == {"line": 0, "character": 0}, show_ed[0]["range"]
        assert show_ed[0]["range"]["end"]["line"] == show_src.count("\n") and show_ed[0]["range"]["end"]["character"] == 0, show_ed[0]["range"]
        assert show_ms < 2000.0, show_ms
        # Showcase comments, strings and contract tokens (#res) stay exact.
        assert "/**\n * xpp-showcase.xpp\n *\n * One standalone showcase file" in show_out, show_out[:400]
        assert "#res == before + 1u32;" in show_out, show_out
        assert '"parse: empty input"' in show_out and '"== X++ showcase =="' in show_out, show_out
        show_furi2 = "file:///tmp/lsp_fmt_showcase_idem.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": show_furi2, "languageId": "xpp", "version": 1, "text": show_out}})
        c.wait_notification("textDocument/publishDiagnostics")
        show_again, _ = c.request("textDocument/formatting", {"textDocument": {"uri": show_furi2}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert show_again == [], (show_ms, show_again)
        for cluri in ("file:///tmp/lsp_format_idem.xpp", "file:///tmp/lsp_fmt_opts.xpp", "file:///tmp/lsp_fmt_opts_idem.xpp", "file:///tmp/lsp_fmt_small.xpp", "file:///tmp/lsp_fmt_small_idem.xpp", "file:///tmp/lsp_fmt_range.xpp", "file:///tmp/lsp_fmt_bad.xpp", "file:///tmp/lsp_fmt_showcase.xpp", "file:///tmp/lsp_fmt_showcase_idem.xpp"):
            c.notify("textDocument/didClose", {"textDocument": {"uri": cluri}})
            c.wait_notification("textDocument/publishDiagnostics")

        # Change with an error publishes a diagnostic; changing back clears it.
        bad = text.replace("return add(b.get(), 1);", "return add(b.get(), 1)")
        c.notify("textDocument/didChange", {
            "textDocument": {"uri": uri, "version": 2},
            "contentChanges": [{"text": bad}],
        })
        diag2 = c.wait_notification("textDocument/publishDiagnostics")
        assert diag2["uri"] == uri and diag2["diagnostics"], diag2
        c.notify("textDocument/didChange", {
            "textDocument": {"uri": uri, "version": 3},
            "contentChanges": [{"text": text}],
        })
        diag3 = c.wait_notification("textDocument/publishDiagnostics")
        assert diag3["uri"] == uri and not diag3["diagnostics"], diag3

        # Incremental change applies a range edit.
        insert_at = byte_pos(text, "i32 main()", 0, 0)
        new_line = "/// extra\n"
        c.notify("textDocument/didChange", {
            "textDocument": {"uri": uri, "version": 4},
            "contentChanges": [{"range": {"start": insert_at, "end": insert_at}, "text": new_line}],
        })
        diag4 = c.wait_notification("textDocument/publishDiagnostics")
        assert not diag4["diagnostics"], diag4

        # Close clears diagnostics.
        c.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
        diag5 = c.wait_notification("textDocument/publishDiagnostics")
        assert diag5["uri"] == uri and diag5["diagnostics"] == [], diag5

        # CRLF positions work in diagnostics.
        crlf = "u32 f() {\r\n  return 1;\r\n};\r\n"
        c.notify("textDocument/didOpen", {
            "textDocument": {"uri": "file:///tmp/lsp_crlf.xpp", "languageId": "xpp", "version": 1, "text": crlf}
        })
        dcrlf = c.wait_notification("textDocument/publishDiagnostics")
        assert not dcrlf["diagnostics"], dcrlf

        # UTF-16 columns after a non-BMP character.
        uni = "/* \U0001F600 */ u32 f() { return 1; };\n"
        uni_uri = "file:///tmp/lsp_utf16.xpp"
        c.notify("textDocument/didOpen", {
            "textDocument": {"uri": uni_uri, "languageId": "xpp", "version": 1, "text": uni}
        })
        c.wait_notification("textDocument/publishDiagnostics")
        up = byte_pos(uni, "f()", 0, 0)
        uhover, _ = c.request("textDocument/hover", {
            "textDocument": {"uri": uni_uri}, "position": up
        })
        assert uhover and "u32 f()" in uhover["contents"]["value"], (up, uhover)

        # Workspace scan finds a file that was never opened.
        ws2, _ = c.request("workspace/symbol", {"query": "extra_fn"})
        assert any(s["name"] == "extra_fn" for s in ws2), ws2

        # Feature parity fixture: generics, docs, comptime globals, anonymous
        # types, method pointers, constructor snippets, semantic docs.
        parity = (
            "/// Generic helper.\n"
            "T id<T: type>(T x) { return x; };\n"
            "comptime u32 N = 4;\n"
            "{ u32; u32; } anonfn(u32 q) { return { q, q }; };\n"
            "method u32(u32) cb = &id;\n"
            "class Ctor {\n"
            "    u32 v;\n"
            "    u32 Ctor(u32 x) { return x; };\n"
            "};\n"
            "u32 use() { { u32 x; u32 y; } Pair = { 1, 2 }; return Pair.x; };\n"
        )
        puri = "file:///tmp/lsp_parity.xpp"
        c.notify("textDocument/didOpen", {
            "textDocument": {"uri": puri, "languageId": "xpp", "version": 1, "text": parity}
        })
        c.wait_notification("textDocument/publishDiagnostics")
        psyms, _ = c.request("textDocument/documentSymbol", {"textDocument": {"uri": puri}})
        pnames = {s["name"] for s in flatten_symbols(psyms)}
        for want in ("id", "N", "Pair", "x", "y", "anonfn", "cb", "Ctor", "v", "use"):
            assert want in pnames, (want, pnames)
        pc = byte_pos(parity, "Pair.x", 0, 5)
        pcomp, _ = c.request("textDocument/completion", {"textDocument": {"uri": puri}, "position": pc})
        plabels = {it["label"] for it in pcomp["items"]}
        assert "x" in plabels and "y" in plabels, plabels
        idpc = byte_pos(parity, "Pair.x", 0, 0)
        # Constructor snippet on class completion.
        cc = byte_pos(parity, "Ctor {", 0, 0)
        ccomp, _ = c.request("textDocument/completion", {"textDocument": {"uri": puri}, "position": cc})
        citem = next((it for it in ccomp["items"] if it["label"] == "Ctor"), None)
        assert citem and citem.get("insertTextFormat") == 2, citem
        assert "${1:x}" in citem["insertText"], citem
        hp = byte_pos(parity, "id<T: type>", 0, 0)
        phover, _ = c.request("textDocument/hover", {"textDocument": {"uri": puri}, "position": hp})
        assert phover and "Generic helper." in phover["contents"]["value"], phover
        assert "<T" in phover["contents"]["value"], phover
        np = byte_pos(parity, "N = 4", 0, 0)
        nhover, _ = c.request("textDocument/hover", {"textDocument": {"uri": puri}, "position": np})
        assert nhover and "N" in nhover["contents"]["value"], nhover
        sem2, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": puri}})
        d2 = sem2["data"]
        assert len(d2) % 5 == 0, sem2
        has_doc_comment = any(d2[i + 3] == 23 and (d2[i + 4] & 256) for i in range(0, len(d2), 5))
        assert has_doc_comment, sem2
        d2t = decode_sem(d2)
        assert any(t == 9 and (m & 512) for (_, _, _, t, m) in d2t), d2t  # generic function is a function with template modifier
        assert any(t == 6 for (_, _, _, t, _) in d2t), d2t  # type parameter

        # Semantic token split: generics, string escapes/delimiters, doc tags.
        for want in ("docTag",):
            assert want in tnames, (want, tnames)
        for want_mod in ("template", "escape", "delimiter"):
            assert want_mod in legend["tokenModifiers"], legend
        t_typ = tnames.index("type")
        t_fn = tnames.index("function")
        t_tp = tnames.index("typeParameter")
        t_str = tnames.index("string")
        t_tag = tnames.index("docTag")
        m_template = 1 << legend["tokenModifiers"].index("template")
        m_escape = 1 << legend["tokenModifiers"].index("escape")
        m_delim = 1 << legend["tokenModifiers"].index("delimiter")
        split_src = (
            "/// @param x value\n"
            "/// @return result\n"
            "T id<T: type>(T x) { return x; };\n"
            "struct Slot<T: type> { T v; };\n"
            "u32 use() {\n"
            '    let a = "a\\nb";\n'
            "    let c = '\\t';\n"
            "    let s = Slot<u32> { .v = 1 };\n"
            "    let r = id<u32>(2);\n"
            "    return a;\n"
            "};\n"
        )
        split_uri = "file:///tmp/lsp_sem_split.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": split_uri, "languageId": "xpp", "version": 1, "text": split_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        ssem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": split_uri}})
        stoks2 = decode_sem(ssem["data"])

        def tok_at(line, col, length=None):
            return [t for t in stoks2 if t[0] == line and t[1] == col and (length is None or t[2] == length)]

        # Generic struct name is a type token; generic function name is a function token.
        slot_decl = tok_at(3, 7, 4)
        assert slot_decl and slot_decl[0][3] == t_typ and (slot_decl[0][4] & m_template), slot_decl
        id_decl = tok_at(2, 2, 2)
        assert id_decl and id_decl[0][3] == t_fn and (id_decl[0][4] & m_template), id_decl
        # T is a type parameter in both the generic function and the generic struct.
        for line, col in ((2, 0), (2, 5), (3, 12), (3, 23)):
            tt = tok_at(line, col, 1)
            assert tt and tt[0][3] == t_tp, (line, col, tt)
        # Usage sites keep generic type/function kinds.
        slot_use = tok_at(7, 12, 4)
        assert slot_use and slot_use[0][3] == t_typ and (slot_use[0][4] & m_template), slot_use
        id_use = tok_at(8, 12, 2)
        assert id_use and id_use[0][3] == t_fn and (id_use[0][4] & m_template), id_use

        # String literal: delimiters, content and escapes are separate ranges.
        assert any(t[3] == t_str and (t[4] & m_delim) for t in tok_at(5, 12, 1)), tok_at(5, 12, 1)
        assert any(t[3] == t_str and not (t[4] & (m_escape | m_delim)) for t in tok_at(5, 13, 1)), tok_at(5, 13, 1)
        esc = tok_at(5, 14, 2)
        assert esc and esc[0][3] == t_str and (esc[0][4] & m_escape), esc
        assert any(t[3] == t_str and not (t[4] & (m_escape | m_delim)) for t in tok_at(5, 16, 1)), tok_at(5, 16, 1)
        assert any(t[3] == t_str and (t[4] & m_delim) for t in tok_at(5, 17, 1)), tok_at(5, 17, 1)
        # Char literal uses the same split.
        assert any(t[3] == t_str and (t[4] & m_delim) for t in tok_at(6, 12, 1)), tok_at(6, 12, 1)
        cesc = tok_at(6, 13, 2)
        assert cesc and cesc[0][3] == t_str and (cesc[0][4] & m_escape), cesc
        assert any(t[3] == t_str and (t[4] & m_delim) for t in tok_at(6, 15, 1)), tok_at(6, 15, 1)

        # Doc tags are separate tokens at exact offsets in both doc comment forms.
        ptag = tok_at(0, 4, 6)
        assert ptag and ptag[0][3] == t_tag, ptag
        rtag = tok_at(1, 4, 7)
        assert rtag and rtag[0][3] == t_tag, rtag
        # The comment text around the tags stays comment tokens.
        assert any(t[3] == tnames.index("comment") for t in tok_at(0, 0, 4)), tok_at(0, 0, 4)
        assert any(t[3] == tnames.index("comment") for t in tok_at(0, 10, 8)), tok_at(0, 10, 8)
        c.notify("textDocument/didClose", {"textDocument": {"uri": split_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Every type parameter in multi-parameter generics is typeParameter,
        # in declarations and in use positions, including enum structs.
        gen_src = (
            "struct Pair<A: type, B: type> { A a; B b; };\n"
            "enum struct Outcome<T: type, E: type> { Ok { T value; }; Err { E error; }; };\n"
            "T pick<T: type, U: type>(T t, U u) { return t; };\n"
        )
        gen_uri = "file:///tmp/lsp_sem_gen.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": gen_uri, "languageId": "xpp", "version": 1, "text": gen_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        gsem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": gen_uri}})
        gtoks = decode_sem(gsem["data"])

        def assert_type_param_at(pos, name_len=1):
            ts = [t for t in gtoks if t[0] == pos["line"] and t[1] == pos["character"] and t[2] == name_len]
            assert ts and ts[0][3] == t_tp, (pos, ts)
            assert not (ts[0][4] & 64), (pos, ts)  # never the comptime modifier

        for needle, off in (
            ("A: type", 0), ("B: type", 0), ("{ A a;", 2), ("B b;", 0),
            ("T: type", 0), ("E: type", 0), ("T value", 0), ("E error", 0),
            ("pick<T", 5), ("U: type", 0), ("(T t", 1), ("U u", 0),
        ):
            assert_type_param_at(byte_pos(gen_src, needle, 0, off))
        # Both parameters of Pair and Outcome are typeParameter on their lines.
        assert sum(1 for t in gtoks if t[0] == 0 and t[3] == t_tp) == 4, gtoks
        assert sum(1 for t in gtoks if t[0] == 1 and t[3] == t_tp) == 4, gtoks
        c.notify("textDocument/didClose", {"textDocument": {"uri": gen_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Doc tags stop after the tag word; email @ and bare @ are not tags.
        doc_src = (
            "/// @param x the value\n"
            "/// @return\n"
            "/// mail a@b and bare @ here\n"
            "/** @param y other */\n"
            "u32 f(u32 x, u32 y) { return x + y; };\n"
        )
        doc_uri = "file:///tmp/lsp_sem_doctag.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": doc_uri, "languageId": "xpp", "version": 1, "text": doc_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        dsem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": doc_uri}})
        dtoks = decode_sem(dsem["data"])
        t_cmt = tnames.index("comment")
        tags = [(t[0], t[1], t[2]) for t in dtoks if t[3] == t_tag]
        assert tags == [(0, 4, 6), (1, 4, 7), (3, 4, 6)], tags
        # The space and value after @param are comment tokens, not tag tokens.
        assert any(t[3] == t_cmt for t in dtoks if (t[0], t[1], t[2]) == (0, 10, 12)), dtoks
        assert any(t[3] == t_cmt for t in dtoks if (t[0], t[1]) == (3, 10)), dtoks
        assert not any(t[3] == t_tag for t in dtoks if t[0] == 2), dtoks
        c.notify("textDocument/didClose", {"textDocument": {"uri": doc_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Multi-root workspace: a second workspace folder is indexed.
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            second = Path(td) / "second.xpp"
            second.write_text("u32 multi_root_fn() { return 2; };\n", encoding="utf-8")
            c2 = Client()
            try:
                root_uri2 = FIXTURE_DIR.as_uri()
                sec_uri = Path(td).as_uri()
                res2, _ = c2.request("initialize", {
                    "processId": os.getpid(),
                    "workspaceFolders": [
                        {"uri": root_uri2, "name": "fixtures"},
                        {"uri": sec_uri, "name": "second"},
                    ],
                    "capabilities": {},
                })
                assert res2["capabilities"]["hoverProvider"] is True
                c2.notify("initialized", {})
                ws3, _ = c2.request("workspace/symbol", {"query": "multi_root_fn"})
                assert any(s["name"] == "multi_root_fn" for s in ws3), ws3
            finally:
                c2.close()

        # Unknown method returns -32601, then server still answers.
        rid = c.next_id
        c.next_id += 1
        c.send({"jsonrpc": "2.0", "id": rid, "method": "no/such", "params": {}})
        err = c.read()
        assert err.get("id") == rid and err.get("error", {}).get("code") == -32601, err

        # Malformed JSON reports -32700 and keeps the server alive.
        c.send_raw(b"Content-Length: 4\r\n\r\nzzzz")
        perr = c.read()
        assert perr.get("error", {}).get("code") == -32700, perr

        # Editor features: folding, selection, highlight, rename, inlay hints, resolve.
        ftext = (
            "u32 add(u32 a, u32 b) { return a + b; };\n"
            "u32 call() {\n"
            "    // one\n"
            "    // two\n"
            "    return add(1, 2);\n"
            "};\n"
        )
        furi = "file:///tmp/lsp_edit.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": furi, "languageId": "xpp", "version": 1, "text": ftext}})
        c.wait_notification("textDocument/publishDiagnostics")
        folds, _ = c.request("textDocument/foldingRange", {"textDocument": {"uri": furi}})
        assert any(f.get("kind") == "region" and f["startLine"] <= 1 and f["endLine"] >= 5 for f in folds), folds
        assert any(f.get("kind") == "comment" and f["startLine"] == 2 and f["endLine"] == 3 for f in folds), folds
        sr, _ = c.request("textDocument/selectionRange", {"textDocument": {"uri": furi}, "positions": [byte_pos(ftext, "add(", 1, 1)]})
        assert sr and "parent" in sr[0] and "parent" in sr[0]["parent"], sr
        hl, _ = c.request("textDocument/documentHighlight", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "u32 a,", 0, 4)})
        assert len(hl) >= 2 and all("range" in h for h in hl), hl
        pr, _ = c.request("textDocument/prepareRename", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "add(", 1, 1)})
        assert pr and pr.get("placeholder") == "add", pr
        rn, _ = c.request("textDocument/rename", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "add(", 1, 1), "newName": "add2"})
        edits = rn.get("changes", {}).get(furi, [])
        assert len(edits) == 2 and all(e["newText"] == "add2" for e in edits), rn
        ih, _ = c.request("textDocument/inlayHint", {"textDocument": {"uri": furi}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 6, "character": 0}}})
        ilabels = [h["label"] for h in ih]
        assert "a: " in ilabels and "b: " in ilabels, ih
        ih0, _ = c.request("textDocument/inlayHint", {"textDocument": {"uri": furi}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 0, "character": 0}}})
        assert ih0 == [], ih0
        let_src = "u32 make() { return 1; };\nu32 use() { let v = make(); return v; };\n"
        let_uri = "file:///tmp/lsp_let_hint.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": let_uri, "languageId": "xpp", "version": 1, "text": let_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        lih, _ = c.request("textDocument/inlayHint", {"textDocument": {"uri": let_uri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 2, "character": 0}}})
        assert any(h["label"] == " : u32" and h.get("kind") == 1 for h in lih), lih
        c.notify("textDocument/didClose", {"textDocument": {"uri": let_uri}})
        c.wait_notification("textDocument/publishDiagnostics")
        fullsem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": furi}})
        rsem, _ = c.request("textDocument/semanticTokens/range", {"textDocument": {"uri": furi}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 0, "character": 30}}})
        assert rsem["data"] and len(rsem["data"]) < len(fullsem["data"]), (rsem, fullsem)
        rc, _ = c.request("completionItem/resolve", {"label": "add", "detail": "u32 add(u32 a, u32 b)"})
        assert rc.get("label") == "add" and rc.get("detail", "").startswith("u32 add"), rc
        # Range formatting trims trailing whitespace in the selected lines.
        rtext = "u32 f() {   \n    return 1;  \n};   \n"
        ruri = "file:///tmp/lsp_rfmt.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": ruri, "languageId": "xpp", "version": 1, "text": rtext}})
        c.wait_notification("textDocument/publishDiagnostics")
        rfmt, _ = c.request("textDocument/rangeFormatting", {"textDocument": {"uri": ruri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 2, "character": 3}}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert rfmt and rfmt[0]["newText"] == "u32 f() {\n    return 1;\n};\n", rfmt
        rfmts, _ = c.request("textDocument/rangesFormatting", {"textDocument": {"uri": ruri}, "ranges": [{"start": {"line": 1, "character": 0}, "end": {"line": 1, "character": 15}}, {"start": {"line": 2, "character": 0}, "end": {"line": 2, "character": 3}}], "options": {"tabSize": 4, "insertSpaces": True}})
        assert len(rfmts) == 2 and rfmts[0]["newText"] == "    return 1;\n" and rfmts[1]["newText"] == "};\n", rfmts
        # Diagnostic codes and a quick fix for a missing semicolon.
        bad = "u32 bad() { return 1 };\n"
        buri = "file:///tmp/lsp_bad.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": buri, "languageId": "xpp", "version": 1, "text": bad}})
        dbad = c.wait_notification("textDocument/publishDiagnostics")
        assert dbad["diagnostics"] and dbad["diagnostics"][0].get("code") == "E2003", dbad
        ca, _ = c.request("textDocument/codeAction", {"textDocument": {"uri": buri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 0, "character": 5}}, "context": {"diagnostics": dbad["diagnostics"]}})
        assert ca and ca[0]["title"] == "Insert `;`" and ca[0]["edit"]["changes"][buri][0]["newText"] == ";", ca
        # Pull diagnostics report matches push diagnostics.
        prd, _ = c.request("textDocument/diagnostic", {"textDocument": {"uri": buri}})
        assert prd["kind"] == "full" and prd["items"] and prd["items"][0]["code"] == "E2003", prd
        assert ca[0].get("diagnostics") and ca[0]["diagnostics"][0]["code"] == "E2003", ca
        rca, _ = c.request("codeAction/resolve", ca[0])
        assert rca["edit"]["changes"][buri][0]["newText"] == ";" and rca["kind"] == "quickfix", rca
        # Declaration alias and call hierarchy.
        decl, _ = c.request("textDocument/declaration", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "add(", 1, 1)})
        assert decl and decl[0]["uri"] == furi, decl
        prep_fn, _ = c.request("textDocument/prepareCallHierarchy", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "add(", 0, 1)})
        assert prep_fn and prep_fn[0]["name"] == "add", prep_fn
        inc_calls, _ = c.request("callHierarchy/incomingCalls", {"item": prep_fn[0]})
        assert any(x["from"]["name"] == "call" and x["fromRanges"] for x in inc_calls), inc_calls
        prep_caller, _ = c.request("textDocument/prepareCallHierarchy", {"textDocument": {"uri": furi}, "position": byte_pos(ftext, "call()", 0, 1)})
        assert prep_caller and prep_caller[0]["name"] == "call", prep_caller
        out_calls, _ = c.request("callHierarchy/outgoingCalls", {"item": prep_caller[0]})
        assert any(o["to"]["name"] == "add" for o in out_calls), out_calls
        # References honor includeDeclaration; typeDefinition resolves variable types.
        add_decl_pos = byte_pos(ftext, "add(", 0, 1)
        refs_all, _ = c.request("textDocument/references", {"textDocument": {"uri": furi}, "position": add_decl_pos, "context": {"includeDeclaration": True}})
        refs_no, _ = c.request("textDocument/references", {"textDocument": {"uri": furi}, "position": add_decl_pos, "context": {"includeDeclaration": False}})
        assert len(refs_no) < len(refs_all), (refs_no, refs_all)
        assert not any(r["range"]["start"]["line"] == 0 and r["range"]["start"]["character"] == 4 for r in refs_no), refs_no
        tp = "struct Vec2 { u32 x; };\nu32 f(Vec2 v) { return v.x; };\n"
        turi = "file:///tmp/lsp_type.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": turi, "languageId": "xpp", "version": 1, "text": tp}})
        c.wait_notification("textDocument/publishDiagnostics")
        tdef, _ = c.request("textDocument/typeDefinition", {"textDocument": {"uri": turi}, "position": byte_pos(tp, "v.x", 0, 0)})
        assert tdef and tdef[0]["uri"] == turi and tdef[0]["range"]["start"]["line"] == 0, tdef
        # Completion resolve adds documentation from the symbol.
        dtext = "/// Docs for foo.\nu32 foo() { return 1; };\n"
        duri = "file:///tmp/lsp_doc.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": duri, "languageId": "xpp", "version": 1, "text": dtext}})
        c.wait_notification("textDocument/publishDiagnostics")
        comp_doc, _ = c.request("textDocument/completion", {"textDocument": {"uri": duri}, "position": byte_pos(dtext, "foo()", 0, 2)})
        foo_item = next((it for it in comp_doc["items"] if it["label"] == "foo"), None)
        assert foo_item and "data" in foo_item, foo_item
        rdoc, _ = c.request("completionItem/resolve", foo_item)
        assert "Docs for foo." in rdoc.get("documentation", {}).get("value", ""), rdoc
        # Document links resolve @static_include paths.
        with tempfile.TemporaryDirectory() as td:
            (Path(td) / "inc.xpp").write_text("u32 incfn() { return 1; };\n", encoding="utf-8")
            mainp = Path(td) / "main.xpp"
            ltext = '@static_include: ["inc.xpp"];\nu32 useinc() { return 1; };\n'
            mainp.write_text(ltext, encoding="utf-8")
            luri = mainp.as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": luri, "languageId": "xpp", "version": 1, "text": ltext}})
            c.wait_notification("textDocument/publishDiagnostics")
            links, _ = c.request("textDocument/documentLink", {"textDocument": {"uri": luri}})
            assert links and links[0]["target"].endswith("/inc.xpp") and "range" in links[0], links
        # Renaming an included sibling updates @static_include paths.
        with tempfile.TemporaryDirectory() as td:
            incp = Path(td) / "a.xpp"
            incp.write_text("u32 inc_a() { return 1; };\n", encoding="utf-8")
            mainp2 = Path(td) / "uses_a.xpp"
            mtext = '@static_include: ["a.xpp"];\nu32 use_a() { return 1; };\n'
            mainp2.write_text(mtext, encoding="utf-8")
            muri = mainp2.as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": muri, "languageId": "xpp", "version": 1, "text": mtext}})
            c.wait_notification("textDocument/publishDiagnostics")
            wren, _ = c.request("workspace/willRenameFiles", {"files": [{"oldUri": incp.as_uri(), "newUri": (Path(td) / "b.xpp").as_uri()}]})
            redits = wren.get("changes", {}).get(muri, [])
            assert len(redits) == 1 and redits[0]["newText"] == "b.xpp", wren
        # Closing a file reloads its disk contents and drops unsaved symbols.
        with tempfile.TemporaryDirectory() as td:
            diskp = Path(td) / "disk.xpp"
            diskp.write_text("u32 disk_fn() { return 1; };\n", encoding="utf-8")
            curi = diskp.as_uri()
            c.notify("textDocument/didOpen", {"textDocument": {"uri": curi, "languageId": "xpp", "version": 1, "text": "u32 unsaved_fn() { return 2; };\n"}})
            c.wait_notification("textDocument/publishDiagnostics")
            wsu, _ = c.request("workspace/symbol", {"query": "unsaved_fn"})
            assert any(s["name"] == "unsaved_fn" for s in wsu), wsu
            c.notify("textDocument/didClose", {"textDocument": {"uri": curi}})
            c.wait_notification("textDocument/publishDiagnostics")
            wsu2, _ = c.request("workspace/symbol", {"query": "unsaved_fn"})
            assert not any(s["name"] == "unsaved_fn" for s in wsu2), wsu2
            wsd, _ = c.request("workspace/symbol", {"query": "disk_fn"})
            assert any(s["name"] == "disk_fn" for s in wsd), wsd

        # Dynamic registration of watched-file notifications.
        c5 = Client()
        try:
            res5, _ = c5.request("initialize", {
                "processId": os.getpid(),
                "rootUri": FIXTURE_DIR.as_uri(),
                "capabilities": {"workspace": {"didChangeWatchedFiles": {"dynamicRegistration": True}}},
            })
            assert res5["capabilities"]["callHierarchyProvider"] is True, res5
            c5.notify("initialized", {})
            reg = c5.read()
            assert reg.get("method") == "client/registerCapability", reg
            assert reg["params"]["registrations"][0]["method"] == "workspace/didChangeWatchedFiles", reg
            c5.send({"jsonrpc": "2.0", "id": reg["id"], "result": None})
            ws5d, _ = c5.request("workspace/symbol", {"query": "extra_fn"})
            assert any(s["name"] == "extra_fn" for s in ws5d), ws5d
            # A renamed workspace removes its symbols only, not siblings with a shared prefix.
            import tempfile
            with tempfile.TemporaryDirectory() as td:
                proj = Path(td) / "proj"; proj.mkdir()
                proj2 = Path(td) / "proj2"; proj2.mkdir()
                (proj / "p1.xpp").write_text("u32 proj_one() { return 1; };\n", encoding="utf-8")
                (proj2 / "p2.xpp").write_text("u32 proj_two() { return 2; };\n", encoding="utf-8")
                c5.notify("workspace/didChangeWorkspaceFolders", {"event": {"added": [{"uri": proj.as_uri(), "name": "proj"}, {"uri": proj2.as_uri(), "name": "proj2"}], "removed": []}})
                wsa, _ = c5.request("workspace/symbol", {"query": "proj_one"})
                wsb, _ = c5.request("workspace/symbol", {"query": "proj_two"})
                assert any(s["name"] == "proj_one" for s in wsa) and any(s["name"] == "proj_two" for s in wsb), (wsa, wsb)
                c5.notify("workspace/didChangeWorkspaceFolders", {"event": {"added": [], "removed": [{"uri": proj.as_uri(), "name": "proj"}]}})
                wsc, _ = c5.request("workspace/symbol", {"query": "proj_one"})
                wsd, _ = c5.request("workspace/symbol", {"query": "proj_two"})
                assert not any(s["name"] == "proj_one" for s in wsc) and any(s["name"] == "proj_two" for s in wsd), (wsc, wsd)
            sd5, _ = c5.request("shutdown", {})
            assert sd5 is None
            c5.notify("exit", {})
            assert c5.proc.wait(timeout=5) == 0
        finally:
            try:
                c5.proc.stdin.close()
            except Exception:
                pass
        # Lazy workspace folders: an empty list at initialize does not scan rootUri.
        c6 = Client()
        try:
            c6.request("initialize", {"processId": os.getpid(), "rootUri": FIXTURE_DIR.as_uri(), "workspaceFolders": [], "capabilities": {}})
            c6.notify("initialized", {})
            wsl, _ = c6.request("workspace/symbol", {"query": "extra_fn"})
            assert not any(s["name"] == "extra_fn" for s in wsl), wsl
            c6.notify("workspace/didChangeWorkspaceFolders", {"event": {"added": [{"uri": FIXTURE_DIR.as_uri(), "name": "fixtures"}], "removed": []}})
            wsl2, _ = c6.request("workspace/symbol", {"query": "extra_fn"})
            assert any(s["name"] == "extra_fn" for s in wsl2), wsl2
            # Removing the last explicit folder must not fall back to rootUri.
            c6.notify("workspace/didChangeWorkspaceFolders", {"event": {"added": [], "removed": [{"uri": FIXTURE_DIR.as_uri(), "name": "fixtures"}]}})
            wsl3, _ = c6.request("workspace/symbol", {"query": "extra_fn"})
            assert not any(s["name"] == "extra_fn" for s in wsl3), wsl3
            sd6, _ = c6.request("shutdown", {})
            assert sd6 is None
            c6.notify("exit", {})
            assert c6.proc.wait(timeout=5) == 0
        finally:
            try:
                c6.proc.stdin.close()
            except Exception:
                pass
        # Lifecycle: request before initialize returns -32002.
        c3 = Client()
        try:
            rid3 = c3.next_id
            c3.next_id += 1
            c3.send({"jsonrpc": "2.0", "id": rid3, "method": "textDocument/hover", "params": {}})
            e3 = c3.read()
            assert e3.get("id") == rid3 and e3.get("error", {}).get("code") == -32002, e3
            c3.notify("exit", {})
            assert c3.proc.wait(timeout=5) == 0
        finally:
            c3.proc.stdin.close()

        # Incremental change applies every entry in contentChanges in order.
        c4 = Client()
        try:
            c4.request("initialize", {"processId": os.getpid(), "rootUri": FIXTURE_DIR.as_uri(), "capabilities": {}})
            c4.notify("initialized", {})
            iuri = "file:///tmp/lsp_inc.xpp"
            c4.notify("textDocument/didOpen", {"textDocument": {"uri": iuri, "languageId": "xpp", "version": 1, "text": "u32 f() { return 1; };\n"}})
            c4.wait_notification("textDocument/publishDiagnostics")
            c4.notify("textDocument/didChange", {
                "textDocument": {"uri": iuri, "version": 2},
                "contentChanges": [
                    {"range": {"start": {"line": 0, "character": 0}, "end": {"line": 0, "character": 0}}, "text": "u32 a() { return 1; };\n"},
                    {"range": {"start": {"line": 1, "character": 0}, "end": {"line": 1, "character": 0}}, "text": "u32 b() { return 1; };\n"},
                ],
            })
            c4.wait_notification("textDocument/publishDiagnostics")
            isyms, _ = c4.request("textDocument/documentSymbol", {"textDocument": {"uri": iuri}})
            inames = {s["name"] for s in flatten_symbols(isyms)}
            assert {"a", "b", "f"} <= inames, inames
            # Missing position returns -32602.
            rid4 = c4.next_id
            c4.next_id += 1
            c4.send({"jsonrpc": "2.0", "id": rid4, "method": "textDocument/hover", "params": {"textDocument": {"uri": iuri}}})
            e4 = c4.read()
            assert e4.get("id") == rid4 and e4.get("error", {}).get("code") == -32602, e4
            # Notifications accepted without a response.
            for method, params in (
                ("textDocument/didSave", {"textDocument": {"uri": iuri}}),
                ("workspace/didChangeWatchedFiles", {"changes": []}),
                ("workspace/didChangeConfiguration", {"settings": {}}),
                ("$/cancelRequest", {"id": 999}),
            ):
                c4.notify(method, params)
            # Workspace folders can be added after initialize.
            with tempfile.TemporaryDirectory() as td:
                (Path(td) / "added.xpp").write_text("u32 added_root_fn() { return 3; };\n", encoding="utf-8")
                c4.notify("workspace/didChangeWorkspaceFolders", {
                    "event": {"added": [{"uri": Path(td).as_uri(), "name": "added"}], "removed": []}
                })
                ws4, _ = c4.request("workspace/symbol", {"query": "added_root_fn"})
                assert any(s["name"] == "added_root_fn" for s in ws4), ws4
                # Watched-file change refreshes closed workspace files.
                (Path(td) / "added.xpp").write_text("u32 added_root_fn2() { return 4; };\n", encoding="utf-8")
                c4.notify("workspace/didChangeWatchedFiles", {"changes": [{"uri": (Path(td) / "added.xpp").as_uri(), "type": 2}]})
                ws5, _ = c4.request("workspace/symbol", {"query": "added_root_fn2"})
                assert any(s["name"] == "added_root_fn2" for s in ws5), ws5
                (Path(td) / "added.xpp").unlink()
                c4.notify("workspace/didChangeWatchedFiles", {"changes": [{"uri": (Path(td) / "added.xpp").as_uri(), "type": 3}]})
                ws5b, _ = c4.request("workspace/symbol", {"query": "added_root_fn2"})
                assert not any(s["name"] == "added_root_fn2" for s in ws5b), ws5b
                c4.notify("workspace/didChangeWorkspaceFolders", {
                    "event": {"added": [], "removed": [{"uri": Path(td).as_uri(), "name": "added"}]}
                })
                ws6, _ = c4.request("workspace/symbol", {"query": "added_root_fn2"})
                assert not any(s["name"] == "added_root_fn2" for s in ws6), ws6
                # File operation notifications keep the workspace index in sync.
                c4.notify("workspace/didChangeWorkspaceFolders", {
                    "event": {"added": [{"uri": Path(td).as_uri(), "name": "added"}], "removed": []}
                })
                ops = Path(td) / "ops.xpp"
                ops.write_text("u32 ops_fn() { return 1; };\n", encoding="utf-8")
                c4.notify("workspace/didCreateFiles", {"files": [{"uri": ops.as_uri()}]})
                ws7, _ = c4.request("workspace/symbol", {"query": "ops_fn"})
                assert any(s["name"] == "ops_fn" for s in ws7), ws7
                wr, _ = c4.request("workspace/willRenameFiles", {"files": [{"oldUri": ops.as_uri(), "newUri": (Path(td) / "ops2.xpp").as_uri()}]})
                assert wr is None, wr
                (Path(td) / "ops2.xpp").write_text("u32 ops_fn2() { return 2; };\n", encoding="utf-8")
                ops.unlink()
                c4.notify("workspace/didRenameFiles", {"files": [{"oldUri": ops.as_uri(), "newUri": (Path(td) / "ops2.xpp").as_uri()}]})
                ws8, _ = c4.request("workspace/symbol", {"query": "ops_fn"})
                assert any(s["name"] == "ops_fn2" for s in ws8) and not any(s["name"] == "ops_fn" for s in ws8), ws8
                c4.notify("workspace/didDeleteFiles", {"files": [{"uri": (Path(td) / "ops2.xpp").as_uri()}]})
                (Path(td) / "ops2.xpp").unlink()
                ws9, _ = c4.request("workspace/symbol", {"query": "ops_fn"})
                assert not any(s["name"] == "ops_fn2" for s in ws9), ws9
                # Workspace diagnostics include broken workspace files.
                wbad = Path(td) / "wbad.xpp"
                wbad.write_text("u32 bad() { return 1 };\n", encoding="utf-8")
                c4.notify("workspace/didCreateFiles", {"files": [{"uri": wbad.as_uri()}]})
                wd, _ = c4.request("workspace/diagnostic", {"previousResultIds": []})
                assert any(it["uri"] == wbad.as_uri() and it["items"] and it["items"][0]["code"] == "E2003" for it in wd["items"]), wd
            sd4, _ = c4.request("shutdown", {})
            assert sd4 is None
            c4.notify("exit", {})
            assert c4.proc.wait(timeout=5) == 0
        finally:
            try:
                c4.proc.stdin.close()
            except Exception:
                pass
        # Qualified resolution, completion, inlay hints and hover fences.
        def start_client(root_uri):
            cc = Client()
            cc.request("initialize", {
                "processId": os.getpid(),
                "rootUri": root_uri,
                "workspaceFolders": [{"uri": root_uri, "name": "ws"}],
                "capabilities": {},
            })
            cc.notify("initialized", {})
            return cc

        def open_file(cc, path, text):
            u = path.as_uri()
            cc.notify("textDocument/didOpen", {"textDocument": {"uri": u, "languageId": "xpp", "version": 1, "text": text}})
            cc.wait_notification("textDocument/publishDiagnostics")
            return u

        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            m_src = "pub module m {\n    pub i32 run(i32 argc, c8** argv) { return 0; };\n};\n"
            opt_src = "pub module m {\n    pub struct Options { bool run; };\n};\n"
            cli_src = "pub module cli {\n    pub i32 run(i32 argc, c8** argv) { return 0; };\n    pub struct Options { bool generator; u32 output; };\n};\n"
            env_src = "pub module catpp {\n    pub class Environment {\n        i32 run(i32 x) { return x; };\n        u32 magic;\n    };\n};\n"
            pt_src = "pub module mod {\n    pub struct Point { u32 x; };\n};\n"
            use_src = (
                "pub module use_m {\n"
                "    i32 call(catpp::Environment& env) {\n"
                "        let a = m::run(0, null);\n"
                "        let b = cli::run(0, null);\n"
                "        env.run(1);\n"
                "        return a + b;\n"
                "    };\n"
                "    u32 get(mod::Point& p) {\n"
                "        return p.x;\n"
                "    };\n"
                "};\n"
            )
            files = {"m.xpp": m_src, "opt.xpp": opt_src, "cli.xpp": cli_src, "env.xpp": env_src, "point.xpp": pt_src, "use.xpp": use_src}
            for pth, src in files.items():
                (tdp / pth).write_text(src, encoding="utf-8")
            for order in (["m.xpp", "opt.xpp"], ["opt.xpp", "m.xpp"]):
                cc = start_client(tdp.as_uri())
                try:
                    uris = {}
                    for name in order + ["cli.xpp", "env.xpp", "point.xpp", "use.xpp"]:
                        uris[name] = open_file(cc, tdp / name, files[name])
                    use_uri = uris["use.xpp"]
                    hp = byte_pos(use_src, "m::run", 0, 4)
                    hv, _ = cc.request("textDocument/hover", {"textDocument": {"uri": use_uri}, "position": hp})
                    val = hv["contents"]["value"]
                    assert val.startswith("```xpp\npub i32 run(i32 argc, c8** argv)\n```\n\n**public function** `m::run`"), repr(val)
                    assert "in module `m`" in val, repr(val)
                    dp = byte_pos(use_src, "m::run", 0, 4)
                    df, _ = cc.request("textDocument/definition", {"textDocument": {"uri": use_uri}, "position": dp})
                    assert len(df) == 1 and df[0]["uri"] == uris["m.xpp"], df
                    assert df[0]["range"] == {"start": byte_pos(m_src, "run(i32", 0, 0), "end": byte_pos(m_src, "run(i32", 0, 3)}, df
                    dc, _ = cc.request("textDocument/declaration", {"textDocument": {"uri": use_uri}, "position": dp})
                    assert dc == df, (dc, df)
                    td_, _ = cc.request("textDocument/typeDefinition", {"textDocument": {"uri": use_uri}, "position": dp})
                    assert td_ == df, (td_, df)
                    m_uri = uris["m.xpp"]
                    mdp = byte_pos(m_src, "run(i32", 0, 1)
                    mdf, _ = cc.request("textDocument/definition", {"textDocument": {"uri": m_uri}, "position": mdp})
                    assert len(mdf) == 1 and mdf[0]["uri"] == m_uri and mdf[0]["range"]["start"] == byte_pos(m_src, "run(i32", 0, 0), (mdf, m_src)
                    ph = byte_pos(use_src, "p.x", 0, 2)
                    phv, _ = cc.request("textDocument/hover", {"textDocument": {"uri": use_uri}, "position": ph})
                    assert "**field** `mod::Point::x`" in phv["contents"]["value"], phv
                    pdef, _ = cc.request("textDocument/definition", {"textDocument": {"uri": use_uri}, "position": ph})
                    assert pdef and pdef[0]["uri"] == uris["point.xpp"], pdef
                    assert pdef[0]["range"]["start"] == byte_pos(pt_src, "x;", 0, 0), (pdef, pt_src)
                    for ctx in ({"triggerKind": 1}, {"triggerKind": 2, "triggerCharacter": ":"}):
                        cp = byte_pos(use_src, "cli::run", 0, 5)
                        comp, _ = cc.request("textDocument/completion", {"textDocument": {"uri": use_uri}, "position": cp, "context": ctx})
                        run_item = next((it for it in comp["items"] if it["label"] == "run"), None)
                        assert run_item and "i32 run(i32 argc, c8** argv)" in run_item["detail"], (ctx, comp)
                    cp2 = byte_pos(use_src, "cli::run", 0, 6)
                    comp2, _ = cc.request("textDocument/completion", {"textDocument": {"uri": use_uri}, "position": cp2, "context": {"triggerKind": 1}})
                    labels2 = {it["label"] for it in comp2["items"]}
                    assert "run" in labels2, labels2
                    assert not any(it.get("detail") == "X++ keyword" for it in comp2["items"]), comp2
                    assert "return" not in labels2, labels2
                    ecp = byte_pos(use_src, "env.run", 0, 4)
                    ecomp, _ = cc.request("textDocument/completion", {"textDocument": {"uri": use_uri}, "position": ecp, "context": {"triggerKind": 1}})
                    elabels = {it["label"] for it in ecomp["items"]}
                    assert "run" in elabels and "magic" in elabels, elabels
                    assert "generator" not in elabels and "output" not in elabels, elabels
                finally:
                    cc.close()

        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            inl_src = (
                "pub module libAether {\n"
                "    pub module v0 {\n"
                "        pub module io {\n"
                "            pub void err(c8* msg) { };\n"
                "        };\n"
                "    };\n"
                "};\n"
                "pub module m {\n"
                "    pub i32 f(i32 a, i32 b) { return a + b; };\n"
                "    pub struct T { i32 x; };\n"
                "    pub T make() { return T { .x = 1 }; };\n"
                "    pub void z() { };\n"
                "};\n"
                "struct S { i32 x; };\n"
                "enum struct E { V { i32 i; } };\n"
                "c8* g(c8* x) { return x; };\n"
                "u32 f2(u32 v) { return v; };\n"
                "u32 use(c8* p) {\n"
                "    let v = m::make();\n"
                "    let s = S { .x = 1 };\n"
                "    let x = E::V { .i = 1 };\n"
                "    m::f(1, 2);\n"
                "    libAether::v0::io::err(\"x\");\n"
                "    m::z();\n"
                "    return g(p) + f2(1);\n"
                "};\n"
            )
            inl_path = tdp / "inlay.xpp"
            inl_path.write_text(inl_src, encoding="utf-8")
            cc = start_client(tdp.as_uri())
            try:
                iuri = open_file(cc, inl_path, inl_src)
                ih3, _ = cc.request("textDocument/inlayHint", {"textDocument": {"uri": iuri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 40, "character": 0}}})
                by_line = {}
                for h in ih3:
                    by_line.setdefault(h["position"]["line"], []).append(h["label"])
                def line_of(sub):
                    return inl_src[:inl_src.index(sub)].count("\n")
                assert set(by_line.get(line_of("m::f(1, 2)"), [])) == {"a: ", "b: "}, (by_line, line_of("m::f(1, 2)"))
                assert by_line.get(line_of('libAether::v0::io::err("x")')) == ["msg: "], by_line
                assert " : T" in by_line.get(line_of("let v = m::make()"), []), by_line
                assert " : S" in by_line.get(line_of("let s = S"), []), by_line
                assert " : E" in by_line.get(line_of("let x = E::V"), []), by_line
                assert not by_line.get(line_of("m::z();"), []), by_line
                assert not by_line.get(line_of("c8* g(c8* x)"), []), by_line
                assert not by_line.get(line_of("u32 f2(u32 v)"), []), by_line
                assert {"x: ", "v: "} <= set(by_line.get(line_of("return g(p) + f2(1)"), [])), by_line
            finally:
                cc.close()

        # Namespace hover (declaration, merged blocks, qualified use), namespace
        # and declaration keyword semantic tokens.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            ns_a = (
                "namespace foo {\n"
                "    pub struct Thing { u32 x; };\n"
                "    pub u32 helper(u32 a) { return a; };\n"
                "    pub comptime u32 LIMIT = 4;\n"
                "    namespace sub { u32 inner() { return 1; }; };\n"
                "};\n"
                "namespace foo::bar {\n"
                "    pub u32 in_bar() { return 2; };\n"
                "};\n"
            )
            ns_b = (
                "namespace foo {\n"
                "    pub u32 extra() { return 3; };\n"
                "};\n"
            )
            ns_use = "u32 call_ns() { return foo::helper(1); };\n"
            (tdp / "ns_a.xpp").write_text(ns_a, encoding="utf-8")
            (tdp / "ns_b.xpp").write_text(ns_b, encoding="utf-8")
            (tdp / "ns_use.xpp").write_text(ns_use, encoding="utf-8")
            cc = start_client(tdp.as_uri())
            try:
                ua = open_file(cc, tdp / "ns_a.xpp", ns_a)
                open_file(cc, tdp / "ns_b.xpp", ns_b)
                uu = open_file(cc, tdp / "ns_use.xpp", ns_use)
                nh, _ = cc.request("textDocument/hover", {"textDocument": {"uri": ua}, "position": byte_pos(ns_a, "namespace foo", 0, 10)})
                nv = nh["contents"]["value"]
                assert "**namespace** `foo`" in nv, nv
                assert "declared in [" in nv and "ns_a.xpp:1" in nv, nv
                assert "Opened in 3 blocks (merged)" in nv, nv
                for want in ("**struct** `Thing`", "**function** `helper`", "**value** `LIMIT`", "**namespace** `sub`", "**function** `extra`"):
                    assert want in nv, (want, nv)
                uh, _ = cc.request("textDocument/hover", {"textDocument": {"uri": uu}, "position": byte_pos(ns_use, "foo::helper", 0, 1)})
                uv = uh["contents"]["value"]
                assert "**namespace** `foo`" in uv and "Opened in 3 blocks (merged)" in uv, uv
                bh, _ = cc.request("textDocument/hover", {"textDocument": {"uri": ua}, "position": byte_pos(ns_a, "foo::bar", 0, 5)})
                bv = bh["contents"]["value"]
                assert "**namespace** `foo::bar`" in bv and "**function** `in_bar`" in bv, bv
                sres, _ = cc.request("textDocument/semanticTokens/full", {"textDocument": {"uri": uu}})
                st = decode_sem(sres["data"])
                foo_pos = byte_pos(ns_use, "foo::helper", 0, 0)
                qq_pos = byte_pos(ns_use, "foo::helper", 0, 3)
                assert any(t[0] == foo_pos["line"] and t[1] == foo_pos["character"] and t[2] == 3 and t[3] == 0 for t in st), st  # foo is namespace
                assert any(t[0] == qq_pos["line"] and t[1] == qq_pos["character"] and t[2] == 2 and t[3] == 15 for t in st), st  # :: is operator
                ks = (
                    "comptime trait Walk() {\n"
                    "    emit { u32 step() { return 1; }; };\n"
                    "};\n"
                    "pub struct S { u32 a; };\n"
                    "enum E { A };\n"
                    "class C { u32 b; };\n"
                    "module m { u32 q() { return 1; }; };\n"
                    "extend S by E1;\n"
                    "extension E1 { provide: { u32 go() { return 2; }; }; };\n"
                    "@static_root: true;\n"
                    "u32 use_kw() { let v = 1; return v; };\n"
                )
                ku = open_file(cc, tdp / "kw.xpp", ks)
                ksres, _ = cc.request("textDocument/semanticTokens/full", {"textDocument": {"uri": ku}})
                ktoks = decode_sem(ksres["data"])
                def has_tok_at(pos, tname, length):
                    ti = tnames.index(tname)
                    return any(t[0] == pos["line"] and t[1] == pos["character"] and t[2] == length and t[3] == ti for t in ktoks)
                for needle, off, length in (
                    ("comptime trait", 0, 8), ("comptime trait", 9, 5),
                    ("pub struct", 0, 3), ("pub struct", 4, 6),
                    ("enum E", 0, 4), ("class C", 0, 5), ("module m", 0, 6),
                    ("extend S", 0, 6), ("extension E1", 0, 9), ("let v", 0, 3),
                ):
                    assert has_tok_at(byte_pos(ks, needle, 0, off), "keyword", length), (needle, off)
                assert has_tok_at(byte_pos(ks, "trait Walk", 0, 6), "trait", 4), ktoks
                assert has_tok_at(byte_pos(ks, "@static_root", 0, 1), "attribute", 11), ktoks
                th, _ = cc.request("textDocument/hover", {"textDocument": {"uri": ku}, "position": byte_pos(ks, "trait Walk", 0, 0)})
                assert th and "**keyword** `trait`" in th["contents"]["value"], th
            finally:
                cc.close()

        # Go to definition on include paths: relative, #include, root include dir, missing.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            (tdp / "lib").mkdir()
            (tdp / "include").mkdir()
            foo_p = tdp / "foo.xpp"
            bar_p = tdp / "lib" / "bar.xpp"
            root_p = tdp / "include" / "rootmod.xpp"
            foo_p.write_text("u32 foo_fn() { return 1; };\n", encoding="utf-8")
            bar_p.write_text("u32 bar_fn() { return 2; };\n", encoding="utf-8")
            root_p.write_text("u32 root_fn() { return 3; };\n", encoding="utf-8")
            inc_src = (
                '@static_include: ["foo.xpp"];\n'
                '#include "lib/bar.xpp"\n'
                'include "rootmod.xpp"\n'
                'include "missing.xpp"\n'
            )
            main_p = tdp / "main.xpp"
            main_p.write_text(inc_src, encoding="utf-8")
            cc = start_client(tdp.as_uri())
            try:
                iu = open_file(cc, main_p, inc_src)
                for needle, target, first in (
                    ('"foo.xpp"', foo_p, "u32 foo_fn() { return 1; };"),
                    ('"lib/bar.xpp"', bar_p, "u32 bar_fn() { return 2; };"),
                    ('"rootmod.xpp"', root_p, "u32 root_fn() { return 3; };"),
                ):
                    pd, _ = cc.request("textDocument/definition", {"textDocument": {"uri": iu}, "position": byte_pos(inc_src, needle, 0, 1)})
                    assert len(pd) == 1 and pd[0]["uri"] == target.as_uri(), (needle, pd)
                    assert pd[0]["range"]["start"] == {"line": 0, "character": 0}, (needle, pd)
                    assert pd[0]["range"]["end"] == {"line": 0, "character": len(first)}, (needle, pd)
                miss, _ = cc.request("textDocument/definition", {"textDocument": {"uri": iu}, "position": byte_pos(inc_src, '"missing.xpp"', 0, 1)})
                assert miss == [], miss
            finally:
                cc.close()

        # Type/variable size and alignment, applied extensions, macro expansion.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            lsrc = (
                "@deprecated;\n"
                "struct Inner { u32 a; u8 b; };\n"
                "enum Color { Red, Green };\n"
                "enum struct Res { Ok { u32 v; }; };\n"
                "@deprecated;\n"
                "struct Outer {\n"
                "    u8 tag;\n"
                "    u32 id;\n"
                "    u16 flags;\n"
                "};\n"
                "comptime trait AddGet() {\n"
                "    emit { u32 get() { return 1; }; };\n"
                "};\n"
                "AddGet Outer;\n"
                "extend Outer by OuterExt;\n"
                "extension OuterExt {\n"
                "    provide: { u32 extra() { return 2; }; };\n"
                "};\n"
                "comptime u32 dbl(u32 n) { return emit { n * 2 }; };\n"
                "comptime let declare(u32 n) {\n"
                "    emit {\n"
                "        u32 v = n;\n"
                "    };\n"
                "};\n"
                "u32 use(Outer o) {\n"
                "    u32 v = 1;\n"
                "    let a = dbl(21);\n"
                "    declare(7);\n"
                "    return a + v + o.id;\n"
                "};\n"
            )
            lp = tdp / "layout.xpp"
            lp.write_text(lsrc, encoding="utf-8")
            luri = lp.as_uri()
            cc = start_client(tdp.as_uri())
            try:
                open_file(cc, lp, lsrc)
                def lh(needle, occ=0, off=0):
                    hv, _ = cc.request("textDocument/hover", {"textDocument": {"uri": luri}, "position": byte_pos(lsrc, needle, occ, off)})
                    return hv["contents"]["value"] if hv else None
                outer = lh("struct Outer", 0, 8)
                assert "**Size:** `12` bytes" in outer and "**Alignment:** `4` bytes" in outer, outer
                assert "**Extended by:**" in outer and "**Extensions:**" not in outer, outer
                for want in ("**attribute** [deprecated](file:///", "**trait** [AddGet](file:///", "- [OuterExt](file:///"):
                    assert want in outer, (want, outer)
                add_line = lsrc[:lsrc.index("AddGet")].count("\n") + 1
                add_col = lsrc.index("AddGet") - lsrc.rfind("\n", 0, lsrc.index("AddGet"))
                assert f"#L{add_line}:{add_col}" in outer, outer
                assert lh("struct Inner", 0, 8).find("**Size:** `8` bytes") >= 0, lh("struct Inner", 0, 8)
                assert "**Size:** `4` bytes" in lh("enum Color", 0, 6), lh("enum Color", 0, 6)
                assert "**Size:** `16` bytes" in lh("enum struct Res", 0, 12), lh("enum struct Res", 0, 12)
                fh = lh("o.id", 0, 2)
                assert "**Type:** `u32`" in fh and "**Size:** `4` bytes" in fh and "**Alignment:** `4` bytes" in fh, fh
                ph = lh("(Outer o", 0, 7)
                assert "**parameter** `use::o`" in ph and "**Size:** `12` bytes" in ph, ph
                vh = lh("u32 v = 1", 0, 4)
                assert "**local variable**" in vh and "**Size:** `4` bytes" in vh, vh
                # Macro hover shows expansion; request returns expansion and ranges.
                dh = lh("dbl(21)", 0, 0)
                assert "**Expands to:**" in dh and "21 * 2" in dh, dh
                dec = lh("dbl(u32", 0, 0)
                assert "**Expands to:**" in dec and "n * 2" in dec, dec
                call_pos = byte_pos(lsrc, "dbl(21)", 0, 0)
                ex, _ = cc.request("xpp/expandMacro", {"textDocument": {"uri": luri}, "position": call_pos})
                assert ex["name"] == "dbl" and "21 * 2" in ex["expansion"] and "n * 2" in ex["template"], ex
                assert ex["uri"] == luri and ex["declaration"]["uri"] == luri, ex
                assert ex["range"]["start"] == call_pos, ex
                assert ex["range"]["end"] == byte_pos(lsrc, "dbl(21)", 0, 7), ex
                decl_pos = byte_pos(lsrc, "dbl(u32", 0, 0)
                assert ex["declaration"]["range"]["start"] == decl_pos, ex
                assert ex["declaration"]["range"]["end"] == byte_pos(lsrc, "dbl(u32", 0, 3), ex
                dc_pos = byte_pos(lsrc, "declare(7)", 0, 0)
                ex2, _ = cc.request("xpp/expandMacro", {"textDocument": {"uri": luri}, "position": dc_pos})
                assert ex2["name"] == "declare" and "u32 v = 7;" in ex2["expansion"], ex2
                assert ex2["range"]["end"] == byte_pos(lsrc, "declare(7)", 0, 10), ex2
                none, _ = cc.request("xpp/expandMacro", {"textDocument": {"uri": luri}, "position": byte_pos(lsrc, "use(Outer", 0, 1)})
                assert none is None, none
            finally:
                cc.close()

        # Standard LSP features: symbols, folding, selection, signature, links,
        # references/highlight, rename, workspace symbols and code actions.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            libp = tdp / "liba.xpp"
            mainp = tdp / "main.xpp"
            incp = tdp / "incl.xpp"
            libsrc = (
                "namespace demo {\n"
                "    /// A point.\n"
                "    pub struct Vec2 {\n"
                "        pub u32 x;\n"
                "        pub u32 y;\n"
                "        pub u32 sum() { return x + y; };\n"
                "    };\n"
                "    pub class Box2 {\n"
                "        pub u32 v;\n"
                "        pub u32 get() { return v; };\n"
                "    };\n"
                "    pub enum Color { Red, Green };\n"
                "    comptime trait AddGet() {\n"
                "        emit { u32 getone() { return 1; }; };\n"
                "    };\n"
                "    comptime u32 twice(u32 n) {\n"
                "        return emit { n * 2 };\n"
                "    };\n"
                "    pub u32 add(u32 a, u32 b) { return a + b; };\n"
                "    pub u32 global_count = 0;\n"
                "};\n"
                "T wrap<T: type>(T v) { return v; };\n"
            )
            mains = (
                "@static_include: [\"liba.xpp\"];\n"
                "// see file:///" + libp.as_posix() + "\n"
                "/* block comment\n"
                "   second line */\n"
                "// add() is mentioned here\n"
                "namespace demo {\n"
                "    u32 calc(Vec2& v, u32 n) {\n"
                "        let s = \"add(v.x)\";\n"
                "        let a = add(v.x, v.y);\n"
                "        let b = twice(n);\n"
                "        let w = wrap<u32>(n);\n"
                "        let q = v.sum();\n"
                "        return a + b + w + q;\n"
                "    };\n"
                "    u32 upd(Vec2& v) {\n"
                "        v.x = 10;\n"
                "        return v.x + demo::global_count + v.sum();\n"
                "    };\n"
                "};\n"
                "u32 caller() { return demo::add(1, 2); };\n"
            )
            incsrc = (
                "#include \"liba.xpp\"\n"
                "#include \"liba.xpp\"\n"
                "include \"liba.xpp\"\n"
                "import \"liba.xpp\"\n"
                "// comment one\n"
                "// comment two\n"
            )
            libp.write_text(libsrc, encoding="utf-8")
            mainp.write_text(mains, encoding="utf-8")
            incp.write_text(incsrc, encoding="utf-8")
            sc = start_client(tdp.as_uri())
            try:
                lu = open_file(sc, libp, libsrc)
                mu = open_file(sc, mainp, mains)
                iu = open_file(sc, incp, incsrc)

                def rq(method, params):
                    res, _ = sc.request(method, params)
                    return res

                # 1. Nested document symbols with kinds and ranges.
                ds_lib = rq("textDocument/documentSymbol", {"textDocument": {"uri": lu}})
                flat_lib = flatten_symbols(ds_lib)
                demo = next(x for x in ds_lib if x["name"] == "demo")
                assert demo["kind"] == 3, demo
                want_kinds = {
                    "Vec2": 23, "Box2": 5, "Color": 10, "AddGet": 11,
                    "twice": 12, "add": 12, "global_count": 13, "wrap": 12,
                    "x": 8, "sum": 6, "Red": 22, "n": 13,
                }
                for name, kind in want_kinds.items():
                    assert any(x["name"] == name and x["kind"] == kind for x in flat_lib), (name, kind, [(x["name"], x["kind"]) for x in flat_lib])
                for x in flat_lib:
                    assert "range" in x and "selectionRange" in x, x
                    rs = (x["range"]["start"]["line"], x["range"]["start"]["character"])
                    re_ = (x["range"]["end"]["line"], x["range"]["end"]["character"])
                    ss = (x["selectionRange"]["start"]["line"], x["selectionRange"]["start"]["character"])
                    se = (x["selectionRange"]["end"]["line"], x["selectionRange"]["end"]["character"])
                    assert rs <= ss <= se <= re_, x
                vec = next(x for x in flat_lib if x["name"] == "Vec2")
                assert {c["name"] for c in vec["children"]} >= {"x", "y", "sum"}, vec
                assert next(c for c in vec["children"] if c["name"] == "sum")["kind"] == 6
                col = next(x for x in flat_lib if x["name"] == "Color")
                assert {c["name"] for c in col["children"]} >= {"Red", "Green"}, col
                addn = next(x for x in flat_lib if x["name"] == "add")
                assert {c["name"] for c in addn["children"]} >= {"a", "b"}, addn
                twice = next(x for x in flat_lib if x["name"] == "twice")
                assert {c["name"] for c in twice["children"]} >= {"n"}, twice
                wrap = next(x for x in flat_lib if x["name"] == "wrap")
                assert {c["name"] for c in wrap["children"]} >= {"T", "v"}, wrap

                # 2. Folding: blocks, comments and include regions.
                fold_main = rq("textDocument/foldingRange", {"textDocument": {"uri": mu}})
                assert any(f["kind"] == "comment" and f["startLine"] == 2 and f["endLine"] == 3 for f in fold_main), fold_main
                assert any(f["kind"] == "region" and f["startLine"] == 5 and f["endLine"] >= 13 for f in fold_main), fold_main
                fold_lib = rq("textDocument/foldingRange", {"textDocument": {"uri": lu}})
                assert any(f["kind"] == "region" and f["startLine"] == 0 for f in fold_lib), fold_lib
                assert any(f["kind"] == "region" and f["startLine"] == 15 and f["endLine"] == 17 for f in fold_lib), fold_lib
                fold_inc = rq("textDocument/foldingRange", {"textDocument": {"uri": iu}})
                assert any(f["kind"] == "imports" and f["startLine"] == 0 and f["endLine"] == 3 for f in fold_inc), fold_inc
                assert any(f["kind"] == "comment" and f["startLine"] == 4 and f["endLine"] == 5 for f in fold_inc), fold_inc

                # 3. Selection range order: identifier, expression, statement, block, function, namespace.
                sel = rq("textDocument/selectionRange", {
                    "textDocument": {"uri": mu},
                    "positions": [byte_pos(mains, "a + b + w + q", 0, 0)],
                })
                assert sel and len(sel) == 1, sel
                cur = sel[0]
                chain = []
                while cur is not None:
                    chain.append(cur["range"])
                    cur = cur.get("parent")
                assert len(chain) >= 6, chain
                assert chain[0]["start"]["line"] == chain[0]["end"]["line"], chain[0]
                assert chain[1]["end"]["character"] - chain[1]["start"]["character"] > chain[0]["end"]["character"] - chain[0]["start"]["character"], chain[:2]
                assert chain[2]["start"]["line"] == chain[2]["end"]["line"], chain[2]
                assert chain[3]["end"]["line"] - chain[3]["start"]["line"] >= 3, chain[3]
                assert any(c["start"]["line"] == 6 and c["start"]["character"] == 4 for c in chain), chain
                assert any(c["start"]["line"] == 5 and c["start"]["character"] == 0 for c in chain), chain

                # 4. Signature help for functions, methods, macros, templates; null outside a call.
                def sig(needle, off):
                    return rq("textDocument/signatureHelp", {
                        "textDocument": {"uri": mu},
                        "position": byte_pos(mains, needle, 0, off),
                    })
                s_add = sig("add(v.x, v.y)", 8)
                assert s_add and s_add["activeParameter"] == 1, s_add
                assert "add" in s_add["signatures"][0]["label"] and len(s_add["signatures"][0]["parameters"]) == 2, s_add
                s_method = sig("v.sum()", 6)
                assert s_method and s_method["activeParameter"] == 0 and "sum" in s_method["signatures"][0]["label"], s_method
                s_macro = sig("twice(n)", 6)
                assert s_macro and s_macro["activeParameter"] == 0 and "twice" in s_macro["signatures"][0]["label"], s_macro
                s_tmpl = sig("wrap<u32>(n)", 11)
                assert s_tmpl and s_tmpl["activeParameter"] == 0 and "wrap" in s_tmpl["signatures"][0]["label"], s_tmpl
                s_none = sig("calc(Vec2&", 2)
                assert s_none is None, s_none

                # 5. Document links: includes and file:/// URL in a comment.
                links = rq("textDocument/documentLink", {"textDocument": {"uri": mu}})
                assert any(l["target"].endswith("/liba.xpp") for l in links), links
                comment_link = [l for l in links if l["range"]["start"]["line"] == 1 and l["target"].endswith("/liba.xpp")]
                assert comment_link, links
                links_inc = rq("textDocument/documentLink", {"textDocument": {"uri": iu}})
                assert len([l for l in links_inc if l["target"].endswith("/liba.xpp")]) == 4, links_inc

                # 6. References and highlights, declaration flag and read/write.
                refs_add = rq("textDocument/references", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "add(v.x, v.y)", 0, 0),
                    "context": {"includeDeclaration": True},
                })
                assert len(refs_add) == 3, refs_add
                assert all(x.get("access") in ("read", "write") for x in refs_add), refs_add
                assert any(x["uri"] == lu and x["access"] == "write" for x in refs_add), refs_add
                refs_add_no = rq("textDocument/references", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "add(v.x, v.y)", 0, 0),
                    "context": {"includeDeclaration": False},
                })
                assert len(refs_add_no) == 2 and all(x["uri"] == mu for x in refs_add_no), refs_add_no
                refs_x = rq("textDocument/references", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "v.x = 10", 0, 2),
                    "context": {"includeDeclaration": True},
                })
                assert len(refs_x) == 5, refs_x
                assert any(x["access"] == "write" and x["uri"] == mu for x in refs_x), refs_x
                refs_x_no = rq("textDocument/references", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "v.x = 10", 0, 2),
                    "context": {"includeDeclaration": False},
                })
                assert len(refs_x_no) == 4 and not any(x["uri"] == lu and x["range"]["start"]["line"] == 3 for x in refs_x_no), refs_x_no
                for needle, off in [
                    ("v.sum()", 2), ("twice(n)", 0), ("demo::global_count", 6),
                    ("demo::add", 0), ("Vec2& v", 0),
                ]:
                    rr = rq("textDocument/references", {
                        "textDocument": {"uri": mu},
                        "position": byte_pos(mains, needle, 0, off),
                        "context": {"includeDeclaration": True},
                    })
                    assert len(rr) >= 2, (needle, rr)
                    assert all(x.get("access") in ("read", "write") for x in rr), (needle, rr)
                hl = rq("textDocument/documentHighlight", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "v.x = 10", 0, 2),
                })
                assert len(hl) >= 2 and any(x["kind"] == 3 for x in hl) and any(x["kind"] == 2 for x in hl), hl

                # 7. Rename: workspace edit with documentChanges, strings/comments untouched.
                pr = rq("textDocument/prepareRename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "add(v.x, v.y)", 0, 0),
                })
                assert pr and pr["placeholder"] == "add", pr
                rn = rq("textDocument/rename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "add(v.x, v.y)", 0, 0),
                    "newName": "plus",
                })
                assert rn and "documentChanges" in rn and rn["documentChanges"], rn
                dc_uris = {c["textDocument"]["uri"] for c in rn["documentChanges"]}
                assert lu in dc_uris and mu in dc_uris, rn
                all_edits = [e for c in rn["documentChanges"] for e in c["edits"]]
                assert len(all_edits) == 3 and all(e["newText"] == "plus" for e in all_edits), all_edits
                assert all(e["range"]["start"]["line"] not in (4, 7) for e in all_edits), all_edits
                rn_x = rq("textDocument/rename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "v.x = 10", 0, 2),
                    "newName": "px",
                })
                assert rn_x and "documentChanges" in rn_x and rn_x["documentChanges"], rn_x
                x_edits = [e for c in rn_x["documentChanges"] for e in c["edits"]]
                assert len(x_edits) == 5, x_edits
                assert all(e["range"]["start"]["line"] != 7 for e in x_edits), x_edits
                assert rq("textDocument/prepareRename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "\"add(v.x)\"", 0, 2),
                }) is None
                assert rq("textDocument/prepareRename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "// add() is", 0, 4),
                }) is None
                assert rq("textDocument/rename", {
                    "textDocument": {"uri": mu},
                    "position": byte_pos(mains, "\"add(v.x)\"", 0, 2),
                    "newName": "plus",
                }) is None

                # 8. Workspace symbols: fuzzy query, kind/location, top 50 cap.
                ws = rq("workspace/symbol", {"query": "demo::ad"})
                assert ws and ws[0]["name"] == "add" and ws[0]["kind"] == 12, ws
                assert ws[0]["location"]["uri"] == lu and "range" in ws[0]["location"], ws
                wst = rq("workspace/symbol", {"query": "tw"})
                assert any(x["name"] == "twice" for x in wst), wst
                bulkp = tdp / "bulk.xpp"
                bulksrc = "".join(f"u32 bulk{i}() {{ return {i}; }};\n" for i in range(70))
                bulkp.write_text(bulksrc, encoding="utf-8")
                open_file(sc, bulkp, bulksrc)
                wsb = rq("workspace/symbol", {"query": "bulk"})
                assert len(wsb) == 50, len(wsb)
                assert all(x["name"].startswith("bulk") and "location" in x for x in wsb), wsb[:2]

                # 9. Code actions: all quick fixes with valid WorkspaceEdits.
                def open_diag(path, src):
                    u = path.as_uri()
                    sc.notify("textDocument/didOpen", {"textDocument": {"uri": u, "languageId": "xpp", "version": 1, "text": src}})
                    dg = sc.wait_notification("textDocument/publishDiagnostics")
                    return u, dg.get("diagnostics", [])

                def check_edit(action):
                    assert action.get("kind") == "quickfix", action
                    ed = action.get("edit")
                    assert ed and (ed.get("changes") or ed.get("documentChanges")), action
                    for uri2, edits in ed.get("changes", {}).items():
                        assert edits, action
                        for e in edits:
                            assert isinstance(e["newText"], str)
                            rs, re2 = e["range"]["start"], e["range"]["end"]
                            assert (rs["line"], rs["character"]) <= (re2["line"], re2["character"]), e
                    for ch in ed.get("documentChanges", []):
                        assert ch["edits"] and ch["textDocument"]["uri"], action

                cases = [
                    ("unktype", "struct Widget { u32 a; };\nu32 f() { Widgte w; return w.a; };\n", "Widgte", "Widget"),
                    ("unkfield", "struct Widget { u32 value; };\nu32 f(Widget& w) { return w.vlaue; };\n", "vlaue", "value"),
                    ("misskw", "struc Thing { u32 x; };\n", "struc", "struct"),
                ]
                for name, src, needle, newtext in cases:
                    cp = tdp / (name + ".xpp")
                    cp.write_text(src, encoding="utf-8")
                    cu, dg = open_diag(cp, src)
                    pos = byte_pos(src, needle, 0, 0)
                    acts = rq("textDocument/codeAction", {
                        "textDocument": {"uri": cu},
                        "range": {"start": pos, "end": {"line": pos["line"], "character": pos["character"] + len(needle)}},
                        "context": {"diagnostics": dg},
                    })
                    assert acts, (name, dg)
                    for a in acts:
                        check_edit(a)
                    hit = [a for a in acts if newtext in json.dumps(a.get("edit", {}))]
                    assert hit, (name, acts)
                    if name == "misskw":
                        assert any("struct" in a["title"] for a in acts), acts
                        assert not any("using" in a["title"] for a in acts), acts
                # Missing semicolon.
                semi_src = "u32 bad() { return 1 };\n"
                sp = tdp / "missemi.xpp"
                sp.write_text(semi_src, encoding="utf-8")
                su, sdg = open_diag(sp, semi_src)
                spos = byte_pos(semi_src, "return 1", 0, 0)
                sacts = rq("textDocument/codeAction", {
                    "textDocument": {"uri": su},
                    "range": {"start": spos, "end": {"line": spos["line"], "character": spos["character"] + 3}},
                    "context": {"diagnostics": sdg},
                })
                semi = [a for a in sacts if a["title"] == "Insert `;`"]
                assert semi, (sacts, sdg)
                for a in sacts:
                    check_edit(a)
                assert semi[0]["edit"]["changes"][su][0]["newText"] == ";"
                # Macro expansion action.
                mpos = byte_pos(mains, "twice(n)", 0, 0)
                macts = rq("textDocument/codeAction", {
                    "textDocument": {"uri": mu},
                    "range": {"start": mpos, "end": {"line": mpos["line"], "character": mpos["character"] + 8}},
                    "context": {"diagnostics": []},
                })
                macro_act = [a for a in macts if "Expand macro `twice`" == a["title"]]
                assert macro_act, macts
                check_edit(macro_act[0])
                mtxt = json.dumps(macro_act[0]["edit"])
                assert "n * 2" in mtxt, mtxt
            finally:
                sc.close()

        # Stdlib namespace gets defaultLibrary; user namespace does not.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td)
            inc = tdp / "include"
            inc.mkdir()
            stdlib_src = (
                "namespace std {\n"
                "    pub u32 magic() { return 1; };\n"
                "};\n"
            )
            user_src = (
                "namespace mine {\n"
                "    pub u32 value() { return 2; };\n"
                "};\n"
                "u32 use_both() { return std::magic() + mine::value(); };\n"
            )
            stdlibp = inc / "std.xpp"
            stdlibp.write_text(stdlib_src, encoding="utf-8")
            userp = tdp / "user.xpp"
            userp.write_text(user_src, encoding="utf-8")
            sc = start_client(tdp.as_uri())
            try:
                su = open_file(sc, stdlibp, stdlib_src)
                uu = open_file(sc, userp, user_src)
                sres, _ = sc.request("textDocument/semanticTokens/full", {"textDocument": {"uri": su}})
                stoks = decode_sem(sres["data"])
                decl_pos = byte_pos(stdlib_src, "namespace std", 0, 10)
                decl_tok = [t for t in stoks if t[0] == decl_pos["line"] and t[1] == decl_pos["character"] and t[2] == 3 and t[3] == 0]
                assert decl_tok and (decl_tok[0][4] & 32), stoks
                ures, _ = sc.request("textDocument/semanticTokens/full", {"textDocument": {"uri": uu}})
                utoks = decode_sem(ures["data"])
                std_pos = byte_pos(user_src, "std::magic", 0, 0)
                mine_pos = byte_pos(user_src, "mine::value", 0, 0)
                std_tok = [t for t in utoks if t[0] == std_pos["line"] and t[1] == std_pos["character"] and t[2] == 3]
                mine_tok = [t for t in utoks if t[0] == mine_pos["line"] and t[1] == mine_pos["character"] and t[2] == 4]
                assert std_tok and std_tok[0][3] == 0 and (std_tok[0][4] & 32), utoks
                assert mine_tok and mine_tok[0][3] == 0 and not (mine_tok[0][4] & 32), utoks
            finally:
                sc.close()

        # Hover links point to the declaration document with an encoded URI;
        # doc comments attach only when directly above the declaration.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td) / "my project"
            tdp.mkdir()
            base_src = (
                "/** Packet doc that must not bleed. */\n"
                "has_tag struct TaggedPacket {\n"
                "    public:\n"
                "    u32 id;\n"
                "};\n"
                "\n"
                "/** Extension contract for the hover. */\n"
                "pub extension Summable {\n"
                "    require: { u32 length(); };\n"
                "};\n"
                "\n"
                "pub struct GlyphSpan {\n"
                "    public:\n"
                "    u32 start;\n"
                "    u32 length() { return 1; };\n"
                "};\n"
                "\n"
                "extend GlyphSpan by Summable;\n"
            )
            basep = tdp / "base lib.xpp"
            basep.write_text(base_src, encoding="utf-8")
            user_src = (
                "/// Stale doc separated by a blank line.\n"
                "\n"
                "pub struct Plain { u32 x; };\n"
                "u32 use_glyph() {\n"
                "    let g = GlyphSpan { .start = 0u32 };\n"
                "    return g.length();\n"
                "};\n"
            )
            userp = tdp / "use main.xpp"
            userp.write_text(user_src, encoding="utf-8")
            sc = start_client(tdp.as_uri())
            try:
                bu = basep.as_uri()
                uu = open_file(sc, userp, user_src)
                assert "%20" in bu and "%20" in uu, (bu, uu)
                decl_pos = byte_pos(base_src, "extension Summable", 0, 10)
                want_link = f"- [Summable]({bu}#L{decl_pos['line'] + 1}:{decl_pos['character'] + 1})"
                bh, _ = sc.request("textDocument/hover", {"textDocument": {"uri": bu}, "position": byte_pos(base_src, "extend GlyphSpan by Summable;", 0, 7)})
                bv = bh["contents"]["value"]
                assert want_link in bv, (want_link, bv)
                assert "#L" + str(byte_pos(base_src, "extend GlyphSpan", 0, 0)["line"] + 1) + ":" not in bv, bv
                sh, _ = sc.request("textDocument/hover", {"textDocument": {"uri": bu}, "position": byte_pos(base_src, "extend GlyphSpan by Summable;", 0, 23)})
                sv = sh["contents"]["value"]
                assert "Extension contract for the hover." in sv, sv
                assert "Packet doc" not in sv and "TaggedPacket" not in sv, sv
                uh, _ = sc.request("textDocument/hover", {"textDocument": {"uri": uu}, "position": byte_pos(user_src, "GlyphSpan {", 0, 2)})
                uv = uh["contents"]["value"]
                assert want_link in uv, (want_link, uv)
                ph, _ = sc.request("textDocument/hover", {"textDocument": {"uri": uu}, "position": byte_pos(user_src, "pub struct Plain", 0, 11)})
                pv = ph["contents"]["value"]
                assert "Stale doc" not in pv, pv
            finally:
                sc.close()

        # Include definition and document links use the same encoded URI form,
        # also when the workspace root URI encodes the drive colon.
        with tempfile.TemporaryDirectory() as td:
            tdp = Path(td) / "space ws"
            tdp.mkdir()
            libp = tdp / "extra lib.xpp"
            lib_src = "namespace std2 { pub u32 magic() { return 1; }; };\n"
            libp.write_text(lib_src, encoding="utf-8")
            main_src = (
                '@static_include: ["extra lib.xpp"];\n'
                '#include "extra lib.xpp"\n'
                'u32 f() { return 1; };\n'
            )
            mainp = tdp / "main file.xpp"
            mainp.write_text(main_src, encoding="utf-8")
            root_uri = tdp.as_uri().replace(":", "%3A", 1)
            sc = start_client(root_uri)
            try:
                mu = open_file(sc, mainp, main_src)
                assert "%20" in mu and "%20" in libp.as_uri(), (mu, libp.as_uri())
                ld, _ = sc.request("textDocument/definition", {"textDocument": {"uri": mu}, "position": byte_pos(main_src, '"extra lib.xpp"', 0, 1)})
                assert ld and ld[0]["uri"] == libp.as_uri(), (ld, libp.as_uri())
                links, _ = sc.request("textDocument/documentLink", {"textDocument": {"uri": mu}})
                targets = [l["target"] for l in links]
                assert targets and all(t == libp.as_uri() for t in targets), (targets, libp.as_uri())
            finally:
                sc.close()

        # `let` inferred types in inlay hints and hover, and Markdown doc comments
        # in both the star+space and the plain no-star block comment forms.
        let_src = (
            "/**\n"
            "    * # Test\n"
            "    * ## Tets2\n"
            "    * Some **bold** and `code` span.\n"
            "    *\n"
            "    * - one\n"
            "    * - two\n"
            "    *\n"
            "    * ```\n"
            "    * u32 x = 1;\n"
            "    * ```\n"
            "*/\n"
            "struct StarDoc { u32 a; };\n"
            "\n"
            "/**\n"
            "# Heading\n"
            "No star **bold** list:\n"
            "- item\n"
            "*/\n"
            "struct PlainDoc { u32 b; };\n"
            "\n"
            "u32 make() { return 1; };\n"
            "u32 use() {\n"
            "    let a = 42u32;\n"
            "    let b = 5;\n"
            "    let c = true;\n"
            "    let d = \"hi\";\n"
            "    let e = 1.5f64;\n"
            "    let f = make();\n"
            "    let g = a + 1u32;\n"
            "    let h = [u32(1), u32(2)];\n"
            "    let i = StarDoc { .a = 1 };\n"
            "    return a;\n"
            "};\n"
        )
        let_md_uri = "file:///tmp/lsp_let_md.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": let_md_uri, "languageId": "xpp", "version": 1, "text": let_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        lih, _ = c.request("textDocument/inlayHint", {"textDocument": {"uri": let_md_uri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": 40, "character": 0}}})
        lines = let_src.split("\n")
        want_labels = {
            "let a = 42u32;": " : u32",
            "let b = 5;": " : i32",
            "let c = true;": " : bool",
            'let d = "hi";': " : c8*",
            "let e = 1.5f64;": " : f64",
            "let f = make();": " : u32",
            "let g = a + 1u32;": " : u32",
            "let h = [u32(1), u32(2)];": " : u32[]",
            "let i = StarDoc { .a = 1 };": " : StarDoc",
        }
        for src_line, want in want_labels.items():
            ln = next(i for i, s in enumerate(lines) if src_line in s)
            got = [h for h in lih if h["position"]["line"] == ln]
            assert len(got) == 1 and got[0]["label"] == want and got[0].get("kind") == 1, (src_line, got)
            name_end = lines[ln].index("let ") + 4 + len(src_line.split()[1])
            assert got[0]["position"]["character"] == name_end, (src_line, got[0], name_end)
        ah, _ = c.request("textDocument/hover", {"textDocument": {"uri": let_md_uri}, "position": byte_pos(let_src, "let a =", 0, 4)})
        assert ah["contents"]["value"] == (
            "```xpp\nlet a: u32\n```\n\n**local variable** `use::a`\n\n"
            "in function `use`\n\n---\n\n**Declared with:** let\n"
            "**Type:** `u32`\n**Size:** `4` bytes\n**Alignment:** `4` bytes\n**Padding:** `0` bytes\n"
            "**Value:** `42u32`"
        ), repr(ah["contents"]["value"])
        for sub, typ in [("let b =", "i32"), ("let c =", "bool"), ('let d =', "c8*"), ("let f =", "u32"), ("let h =", "u32[]")]:
            hh, _ = c.request("textDocument/hover", {"textDocument": {"uri": let_md_uri}, "position": byte_pos(let_src, sub, 0, 4)})
            hv = hh["contents"]["value"]
            assert f"```xpp\nlet {sub.split()[1]}: {typ}\n```" in hv, (sub, hv)
            assert "**Declared with:** let" in hv and f"**Type:** `{typ}`" in hv, (sub, hv)
        sh, _ = c.request("textDocument/hover", {"textDocument": {"uri": let_md_uri}, "position": byte_pos(let_src, "struct StarDoc", 0, 7)})
        sv = sh["contents"]["value"]
        assert sh["contents"]["kind"] == "markdown", sh
        assert "# Test\n## Tets2\nSome **bold** and `code` span.\n\n- one\n- two\n\n```\nu32 x = 1;\n```" in sv, repr(sv)
        assert "* # Test" not in sv and "* ## Tets2" not in sv, repr(sv)
        ph, _ = c.request("textDocument/hover", {"textDocument": {"uri": let_md_uri}, "position": byte_pos(let_src, "struct PlainDoc", 0, 7)})
        pv = ph["contents"]["value"]
        assert ph["contents"]["kind"] == "markdown", ph
        assert "# Heading\nNo star **bold** list:\n- item" in pv, repr(pv)
        c.notify("textDocument/didClose", {"textDocument": {"uri": let_md_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Markdown doc comments keep bold, inline code, lists and links in hover.
        # The `*` decoration strip must not eat the first star of `**bold**`,
        # `*italic*` or a no-star Markdown line.
        md_path = FIXTURE_DIR / "markdown_hover.xpp"
        md_src = md_path.read_text(encoding="utf-8")
        md_uri = md_path.as_uri()
        c.notify("textDocument/didOpen", {"textDocument": {"uri": md_uri, "languageId": "xpp", "version": 1, "text": md_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        md_want = (
            ("struct StarMarkdown", 0, 7,
             "**Bold** text with `code` and a [link](https://example.com).\n\n- first item\n- second item"),
            ("struct OpenLineMarkdown", 0, 7,
             "**Bold** summary on the open line with `code` and [link](https://example.com):\n- first item\n- second item"),
            ("struct PlainMarkdown", 0, 7,
             "**Bold** summary without star decoration, `code` and [link](https://example.com):\n- first item\n- second item"),
        )
        for needle, occ, off, want in md_want:
            mh, _ = c.request("textDocument/hover", {"textDocument": {"uri": md_uri}, "position": byte_pos(md_src, needle, occ, off)})
            assert mh and mh["contents"]["kind"] == "markdown", (needle, mh)
            mv = mh["contents"]["value"]
            assert want in mv, (needle, repr(mv))
            assert "\n*Bold**" not in mv, (needle, repr(mv))
        # Hover on a usage resolves to the same Markdown docs.
        uh, _ = c.request("textDocument/hover", {"textDocument": {"uri": md_uri}, "position": byte_pos(md_src, "StarMarkdown a", 0, 1)})
        assert uh["contents"]["kind"] == "markdown", uh
        assert "**Bold** text with `code` and a [link](https://example.com).\n\n- first item\n- second item" in uh["contents"]["value"], repr(uh)
        c.notify("textDocument/didClose", {"textDocument": {"uri": md_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Call hierarchy covers functions, methods and macros across the workspace:
        # item fields, grouped fromRanges, cross-file callers, generics, self-recursion
        # skip and the 200 item cap.
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            wdir = Path(td)
            ch_src = (
                "module alpha {\n"
                "    pub u32 target(u32 n) { return n; };\n"
                "    pub u32 caller(u32 n) { return target(n) + target(n + 1u32); };\n"
                "    pub struct Box {\n"
                "        u32 v;\n"
                "        pub u32 method(u32 x) { return target(x); };\n"
                "        pub u32 wrap() { return this.method(1u32); };\n"
                "    };\n"
                "    pub comptime u32 macro_double(u32 n) { return n * 2u32; };\n"
                "    pub u32 use_macro() { return macro_double(3u32); };\n"
                "    pub u32 rec(u32 n) { return rec(n); };\n"
                "    pub u32 gen_id<T: type>(T x) { return 1u32; };\n"
                "    pub u32 use_gen() { return gen_id<u32>(3u32); };\n"
                "};\n"
            )
            ch_b_src = "u32 caller_b() { return alpha::target(2u32); };\n"
            cap_src = "\n".join(
                ["u32 tcap(u32 n) { return n; };"]
                + ["u32 cap_%d() { return tcap(%du32); };" % (i, i) for i in range(205)]
            ) + "\n"
            (wdir / "ch_a.xpp").write_text(ch_src, encoding="utf-8")
            (wdir / "ch_b.xpp").write_text(ch_b_src, encoding="utf-8")
            (wdir / "ch_cap.xpp").write_text(cap_src, encoding="utf-8")
            chc = Client()
            try:
                chc.request("initialize", {
                    "processId": os.getpid(),
                    "rootUri": wdir.as_uri(),
                    "workspaceFolders": [{"uri": wdir.as_uri(), "name": "ch"}],
                    "capabilities": {},
                })
                chc.notify("initialized", {})
                ch_uri = (wdir / "ch_a.xpp").as_uri()
                chc.notify("textDocument/didOpen", {"textDocument": {"uri": ch_uri, "languageId": "xpp", "version": 1, "text": ch_src}})
                chc.wait_notification("textDocument/publishDiagnostics")

                def ch_item_ok(it, name, detail=None, kind=None):
                    for key in ("name", "kind", "detail", "uri", "range", "selectionRange"):
                        assert key in it, (key, it)
                    assert it["name"] == name, it
                    if detail is not None:
                        assert it["detail"] == detail, it
                    if kind is not None:
                        assert it["kind"] == kind, it
                    rng, sel = it["range"], it["selectionRange"]
                    assert (sel["start"]["line"], sel["start"]["character"]) >= (rng["start"]["line"], rng["start"]["character"]), it
                    assert (sel["end"]["line"], sel["end"]["character"]) <= (rng["end"]["line"], rng["end"]["character"]), it

                def ch_prep(needle, occ=0, off=1):
                    r, _ = chc.request("textDocument/prepareCallHierarchy", {"textDocument": {"uri": ch_uri}, "position": byte_pos(ch_src, needle, occ, off)})
                    assert r and len(r) == 1, (needle, r)
                    return r[0]

                it = ch_prep("target(")
                ch_item_ok(it, "target", "alpha::target", 12)
                assert it["uri"] == ch_uri, it
                inc, _ = chc.request("callHierarchy/incomingCalls", {"item": it})
                by = {x["from"]["name"]: x for x in inc}
                assert set(by) == {"caller", "method", "caller_b"}, list(by)
                ch_item_ok(by["caller"]["from"], "caller", "alpha::caller", 12)
                assert len(by["caller"]["fromRanges"]) == 2, by["caller"]
                ch_item_ok(by["method"]["from"], "method", "alpha::Box::method", 6)
                assert len(by["method"]["fromRanges"]) == 1, by["method"]
                ch_item_ok(by["caller_b"]["from"], "caller_b", "caller_b", 12)
                assert by["caller_b"]["from"]["uri"] == (wdir / "ch_b.xpp").as_uri(), by["caller_b"]

                call_it = ch_prep("caller(")
                out, _ = chc.request("callHierarchy/outgoingCalls", {"item": call_it})
                assert len(out) == 1 and out[0]["to"]["name"] == "target" and len(out[0]["fromRanges"]) == 2, out

                meth_it = ch_prep("method(")
                ch_item_ok(meth_it, "method", "alpha::Box::method", 6)
                mout, _ = chc.request("callHierarchy/outgoingCalls", {"item": meth_it})
                assert any(x["to"]["name"] == "target" and x["to"]["detail"] == "alpha::target" for x in mout), mout
                wrap_it = ch_prep("wrap(")
                wout, _ = chc.request("callHierarchy/outgoingCalls", {"item": wrap_it})
                assert any(x["to"]["name"] == "method" and x["to"]["kind"] == 6 for x in wout), wout

                mac_it = ch_prep("macro_double(")
                ch_item_ok(mac_it, "macro_double", "alpha::macro_double", 12)
                minc, _ = chc.request("callHierarchy/incomingCalls", {"item": mac_it})
                assert any(x["from"]["name"] == "use_macro" and len(x["fromRanges"]) == 1 for x in minc), minc
                um_it = ch_prep("use_macro(")
                mout, _ = chc.request("callHierarchy/outgoingCalls", {"item": um_it})
                assert any(x["to"]["name"] == "macro_double" and x["to"]["detail"] == "alpha::macro_double" for x in mout), mout

                gen_it = ch_prep("gen_id<")
                ginc, _ = chc.request("callHierarchy/incomingCalls", {"item": gen_it})
                assert any(x["from"]["name"] == "use_gen" for x in ginc), ginc
                ug_it = ch_prep("use_gen(")
                gout, _ = chc.request("callHierarchy/outgoingCalls", {"item": ug_it})
                assert any(x["to"]["name"] == "gen_id" for x in gout), gout

                rec_it = ch_prep("rec(")
                rinc, _ = chc.request("callHierarchy/incomingCalls", {"item": rec_it})
                rout, _ = chc.request("callHierarchy/outgoingCalls", {"item": rec_it})
                assert rinc == [] and rout == [], (rinc, rout)

                cap_uri = (wdir / "ch_cap.xpp").as_uri()
                chc.notify("textDocument/didOpen", {"textDocument": {"uri": cap_uri, "languageId": "xpp", "version": 1, "text": cap_src}})
                chc.wait_notification("textDocument/publishDiagnostics")
                capp, _ = chc.request("textDocument/prepareCallHierarchy", {"textDocument": {"uri": cap_uri}, "position": byte_pos(cap_src, "tcap(", 0, 1)})
                assert capp and capp[0]["name"] == "tcap", capp
                capinc, _ = chc.request("callHierarchy/incomingCalls", {"item": capp[0]})
                assert len(capinc) == 200, len(capinc)
                assert all(x["from"]["name"].startswith("cap_") and x["fromRanges"] for x in capinc), capinc[:2]
            finally:
                chc.close()

        # `bounded` uses in block-trait structs and constraint lists get the trait token
        # with the comptime modifier (not plain keyword); trait declarations stay as they are.
        b_src = (
            "comptime trait bounded() {\n"
            "    emit { pub bool is_valid() { return true; }; };\n"
            "};\n"
            "bounded struct X { u32 a; };\n"
            "u32 use_bound<T: bounded>(T x) { return 1; };\n"
        )
        b_uri = "file:///tmp/lsp_bounded.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": b_uri, "languageId": "xpp", "version": 1, "text": b_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        bsem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": b_uri}})
        btoks = decode_sem(bsem["data"])
        t_trait = tnames.index("trait")
        m_comp = 1 << legend["tokenModifiers"].index("comptime")
        blines = b_src.split("\n")
        def bounded_tok(line, col):
            return [t for t in btoks if t[0] == line and t[1] == col and t[2] == 7]
        decl = bounded_tok(0, blines[0].index("bounded"))
        assert decl and decl[0][3] == t_trait and (decl[0][4] & m_comp) == m_comp and (decl[0][4] & 3) == 3, decl
        use_struct = bounded_tok(3, blines[3].index("bounded"))
        assert use_struct and use_struct[0][3] == t_trait and (use_struct[0][4] & m_comp) == m_comp and (use_struct[0][4] & 3) == 0, use_struct
        use_bound = bounded_tok(4, blines[4].index("bounded"))
        assert use_bound and use_bound[0][3] == t_trait and (use_bound[0][4] & m_comp) == m_comp and (use_bound[0][4] & 3) == 0, use_bound
        c.notify("textDocument/didClose", {"textDocument": {"uri": b_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        nb_src = "bounded struct Y { u32 b; };\nu32 f<T: bounded>(T x) { return 1; };\n"
        nb_uri = "file:///tmp/lsp_bounded_plain.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": nb_uri, "languageId": "xpp", "version": 1, "text": nb_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        nbsem, _ = c.request("textDocument/semanticTokens/full", {"textDocument": {"uri": nb_uri}})
        nbtoks = decode_sem(nbsem["data"])
        for line in (0, 1):
            col = nb_src.split("\n")[line].index("bounded")
            got = [t for t in nbtoks if t[0] == line and t[1] == col and t[2] == 7]
            assert got and got[0][3] == t_trait and (got[0][4] & m_comp) == m_comp and (got[0][4] & 3) == 0, (line, got)
        c.notify("textDocument/didClose", {"textDocument": {"uri": nb_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Hover guard: type and trait hovers in a large workspace must not scan
        # every token of every document. Use a copy of the showcase file and the
        # exact zero-based IDE positions. Without the guard these positions take
        # seconds or hang.
        import threading, time
        with tempfile.TemporaryDirectory() as td:
            wdir = Path(td)
            for f in range(100):
                lines = []
                for j in range(30):
                    lines.append(f"u32 g_{f}_{j}(u32 x) {{ let y_{f}_{j} = x + {j}u32; return y_{f}_{j}; }};")
                (wdir / f"g{f}.xpp").write_text("\n".join(lines) + "\n", encoding="utf-8")
            show_path = wdir / "xpp-showcase.xpp"
            show_text = (Path(__file__).resolve().parent / "showcase" / "xpp-showcase.xpp").read_text(encoding="utf-8")
            show_path.write_text(show_text, encoding="utf-8")
            # An encoded drive colon makes the open document and the scanned
            # copy of the same file use different URI spellings, as in the IDE.
            show_uri = show_path.as_uri().replace(":", "%3A", 1)
            hc2 = Client()
            try:
                hc2.request("initialize", {
                    "processId": os.getpid(),
                    "rootUri": wdir.as_uri(),
                    "workspaceFolders": [{"uri": wdir.as_uri(), "name": "hover"}],
                    "capabilities": {},
                })
                hc2.notify("initialized", {})
                hc2.notify("textDocument/didOpen", {"textDocument": {"uri": show_uri, "languageId": "xpp", "version": 1, "text": show_text}})
                hc2.wait_notification("textDocument/publishDiagnostics")

                def hover_at(line, ch, budget):
                    box = []
                    def go():
                        try:
                            box.append(hc2.request("textDocument/hover", {"textDocument": {"uri": show_uri}, "position": {"line": line, "character": ch}}))
                        except Exception as exc:
                            box.append(exc)
                    t0 = time.time()
                    th = threading.Thread(target=go, daemon=True)
                    th.start()
                    th.join(budget)
                    if th.is_alive():
                        hc2.proc.kill()
                        raise AssertionError(f"hover {line}:{ch} timed out after {budget}s")
                    if not box:
                        raise AssertionError(f"hover {line}:{ch} gave no reply")
                    if isinstance(box[0], Exception):
                        raise box[0]
                    return box[0][0], time.time() - t0

                # Warm up: the first hover scans the workspace.
                warm, _ = hover_at(161, 21, 5.0)
                assert warm is None, warm
                h1, dt1 = hover_at(189, 12, 2.0)
                assert h1 and "comptime void bounded()" in h1["contents"]["value"] and "**trait**" in h1["contents"]["value"], h1
                h2, dt2 = hover_at(189, 29, 2.0)
                v2 = h2["contents"]["value"] if h2 else ""
                assert "struct GlyphSpan" in v2 and "**Extended by:**" in v2, h2
                assert "- [Summable](" in v2 and v2.count("[Summable]") == 1, v2
                assert "**extend**" not in v2 and "**Extensions:**" not in v2, v2
                assert "#L221:23)" in v2, v2
                assert v2.index("**Alignment:**") < v2.index("\n\n---\n\n") < v2.index("Half-open byte range") < v2.index("\n\n---\n\n", v2.index("Half-open byte range")) < v2.index("**Extended by:**") < v2.index("**Members:**"), v2
                h3, dt3 = hover_at(246, 21, 2.0)
                v3 = h3["contents"]["value"] if h3 else ""
                assert "struct GlyphSpan" in v3 and "- [Summable](" in v3 and v3.count("[Summable]") == 1, h3
                assert "**Extended by:**" in v3 and "**extend**" not in v3, h3
                h4, dt4 = hover_at(238, 30, 2.0)
                assert h4 and "u32 double_length(u32 extra)" in h4["contents"]["value"], h4
                assert max(dt1, dt2, dt3, dt4) < 1.0, (dt1, dt2, dt3, dt4)

                # Sweep every position (UTF-16 characters) of the showcase file.
                # Each hover must answer inside the budget.
                budget = 0.25
                worst = (0.0, (0, 0))
                for li, line in enumerate(show_text.split("\n")):
                    width = len(line.encode("utf-16-le")) // 2
                    for ch in range(width + 1):
                        a = time.time()
                        hc2.send({"jsonrpc": "2.0", "id": hc2.next_id, "method": "textDocument/hover", "params": {"textDocument": {"uri": show_uri}, "position": {"line": li, "character": ch}}})
                        rid = hc2.next_id
                        hc2.next_id += 1
                        while True:
                            msg = hc2.read()
                            if msg.get("id") == rid:
                                break
                        dt = time.time() - a
                        if dt > worst[0]:
                            worst = (dt, (li, ch))
                        if dt > budget:
                            hc2.proc.kill()
                            raise AssertionError(f"hover {li}:{ch} took {dt:.3f}s over {budget}s")
                assert worst[0] < budget, worst
            finally:
                try:
                    hc2.close()
                except Exception:
                    pass

        # Type hover markdown: deduplicated extension links, `Extended by:`
        # heading, entry text, link target and section order with and without
        # a doc comment.
        hs_src = (
            "module demo {\n"
            "/** Extension doc. */\n"
            "pub extension Summable {\n"
            "    require: { u32 length(); };\n"
            "};\n"
            "\n"
            "/** Widget doc. */\n"
            "pub struct Widget {\n"
            "    public:\n"
            "    u32 length() { return 1u32; };\n"
            "};\n"
            "extend Widget by Summable;\n"
            "\n"
            "pub struct Plain {\n"
            "    public:\n"
            "    u32 length() { return 1u32; };\n"
            "};\n"
            "extend Plain by Summable;\n"
            "\n"
            "/** DocOnly doc. */\n"
            "pub struct DocOnly {\n"
            "    public:\n"
            "    u32 length() { return 1u32; };\n"
            "};\n"
            "\n"
            "pub struct Bare {\n"
            "    public:\n"
            "    u32 length() { return 1u32; };\n"
            "};\n"
            "};\n"
        )
        hs_uri = "file:///tmp/lsp_hover_sections.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": hs_uri, "languageId": "xpp", "version": 1, "text": hs_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        def hs_hover(needle, off=0):
            h, _ = c.request("textDocument/hover", {"textDocument": {"uri": hs_uri}, "position": byte_pos(hs_src, needle, 0, off)})
            assert h and h["contents"]["kind"] == "markdown", (needle, h)
            return h["contents"]["value"]
        w = hs_hover("struct Widget", 7)
        assert "**Extended by:**" in w and "**Extensions:**" not in w, w
        assert w.count("[Summable]") == 1, w
        assert "- [Summable](" in w and "**extend**" not in w, w
        decl = byte_pos(hs_src, "extension Summable", 0, 10)
        want_frag = f"#L{decl['line'] + 1}:{decl['character'] + 1})"
        assert want_frag in w, (want_frag, w)
        assert "Widget doc." in w and "**Members:**" in w, w
        seq1 = [
            w.index("```xpp"),
            w.index("**struct**"),
            w.index("in module `demo`"),
            w.index("**Size:**"),
            w.index("**Alignment:**"),
            w.index("\n\n---\n\n"),
            w.index("Widget doc."),
            w.index("\n\n---\n\n", w.index("Widget doc.")),
            w.index("**Extended by:**"),
            w.index("**Members:**"),
        ]
        assert seq1 == sorted(seq1), (seq1, w)
        p = hs_hover("struct Plain", 7)
        assert "**Extended by:**" in p and p.count("[Summable]") == 1, p
        assert "- [Summable](" in p and "**extend**" not in p, p
        # Plain has no own doc, so the applied extension supplies the doc.
        assert "Extension doc." in p, p
        assert p.count("\n\n---\n\n") == 2 and "---\n\n---" not in p, p
        seq2 = [p.index("**Alignment:**"), p.index("\n\n---\n\n"), p.index("Extension doc."), p.index("\n\n---\n\n", p.index("Extension doc.")), p.index("**Extended by:**"), p.index("**Members:**")]
        assert seq2 == sorted(seq2), (seq2, p)
        d = hs_hover("struct DocOnly", 7)
        assert "DocOnly doc." in d and "**Extended by:**" not in d, d
        assert d.count("\n\n---\n\n") == 2, d
        s1 = d.index("\n\n---\n\n", d.index("**Alignment:**"))
        s2 = d.index("\n\n---\n\n", d.index("DocOnly doc."))
        assert s1 < d.index("DocOnly doc.") < s2 < d.index("**Members:**"), d
        b = hs_hover("struct Bare", 7)
        assert "**Extended by:**" not in b and "Bare doc" not in b, b
        assert b.count("\n\n---\n\n") == 1, b
        assert b.index("**Alignment:**") < b.index("\n\n---\n\n") < b.index("**Members:**"), b
        c.notify("textDocument/didClose", {"textDocument": {"uri": hs_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Export re-exports resolve to the canonical public symbol and hide private items.
        ex_a = (
            "export module libAether {\n"
            "    @static_root: true;\n"
            "    pub module memory {\n"
            "        pub module c {\n"
            "            pub i32 seven() { return 7; };\n"
            "            i32 secret() { return 9; };\n"
            "        };\n"
            "    };\n"
            "};\n"
        )
        ex_b = "export module lib {\n    @static_root: true;\n    export libAether::memory;\n};\n"
        ex_main = "@static_include: [\"a.xpp\", \"b.xpp\"];\ni32 main() {\n    return lib::memory::c::seven();\n};\n"
        ex_root = "file:///tmp/xpp_export_lsp"
        ex_uris = [ex_root + "/a.xpp", ex_root + "/b.xpp", ex_root + "/main.xpp"]
        for u, t in zip(ex_uris, [ex_a, ex_b, ex_main]):
            c.notify("textDocument/didOpen", {"textDocument": {"uri": u, "languageId": "xpp", "version": 1, "text": t}})
            c.wait_notification("textDocument/publishDiagnostics")
        pos = byte_pos(ex_main, "seven")
        edef, _ = c.request("textDocument/definition", {"textDocument": {"uri": ex_uris[2]}, "position": pos})
        assert edef and edef[0]["uri"] == ex_uris[0], edef
        assert edef[0]["range"]["start"]["line"] == 4, edef
        ex_priv = ex_main.replace("seven", "secret")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ex_uris[2], "version": 2}, "contentChanges": [{"text": ex_priv}]})
        c.wait_notification("textDocument/publishDiagnostics")
        pos2 = byte_pos(ex_priv, "secret")
        pdef, _ = c.request("textDocument/definition", {"textDocument": {"uri": ex_uris[2]}, "position": pos2})
        assert not pdef, pdef
        for u in ex_uris:
            c.notify("textDocument/didClose", {"textDocument": {"uri": u}})
            c.wait_notification("textDocument/publishDiagnostics")

        # Transitive and cyclic exports follow the exported view everywhere,
        # and exported-view completion never offers private members.
        ex2_a = (
            "export module exp2Aether {\n"
            "    @static_root: true;\n"
            "    pub module memory {\n"
            "        pub module c {\n"
            "            pub i32 seven() { return 7; };\n"
            "            i32 secret() { return 9; };\n"
            "        };\n"
            "    };\n"
            "};\n"
        )
        ex2_b = "export module exp2Mid {\n    @static_root: true;\n    export exp2Aether::memory;\n};\n"
        ex2_c = "export module exp2Top {\n    @static_root: true;\n    export exp2Mid::memory;\n};\n"
        cyc_a = "export module exp2CycA {\n    @static_root: true;\n    export exp2CycB::m;\n};\n"
        cyc_b = "export module exp2CycB {\n    @static_root: true;\n    export exp2CycReal::m;\n};\n"
        cyc_r = (
            "export module exp2CycReal {\n"
            "    @static_root: true;\n"
            "    pub module m {\n"
            "        pub i32 z() { return 5; };\n"
            "    };\n"
            "    export exp2CycA::m;\n"
            "};\n"
        )
        ex2_main = (
            '@static_include: ["exp2_a.xpp", "exp2_b.xpp", "exp2_c.xpp", "cyc_a.xpp", "cyc_b.xpp", "cyc_real.xpp"];\n'
            "i32 main() {\n"
            "    i32 a = exp2Top::memory::c::seven();\n"
            "    i32 b = exp2Top::memory::c::secret();\n"
            "    i32 d = exp2CycA::m::z();\n"
            "    return a + b + d;\n"
            "};\n"
        )
        ex2_root = "file:///tmp/xpp_export_lsp2"
        ex2_files = [
            ex2_root + "/exp2_a.xpp", ex2_a,
            ex2_root + "/exp2_b.xpp", ex2_b,
            ex2_root + "/exp2_c.xpp", ex2_c,
            ex2_root + "/cyc_a.xpp", cyc_a,
            ex2_root + "/cyc_b.xpp", cyc_b,
            ex2_root + "/cyc_real.xpp", cyc_r,
            ex2_root + "/main.xpp", ex2_main,
        ]
        for fi in range(0, len(ex2_files), 2):
            c.notify("textDocument/didOpen", {"textDocument": {"uri": ex2_files[fi], "languageId": "xpp", "version": 1, "text": ex2_files[fi + 1]}})
            dg = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
            assert not any(d.get("severity") == 1 for d in dg), (ex2_files[fi], dg)
        ex2_main_uri = ex2_root + "/main.xpp"
        pos = byte_pos(ex2_main, "seven")
        ex2_def, _ = c.request("textDocument/definition", {"textDocument": {"uri": ex2_main_uri}, "position": pos})
        assert ex2_def and ex2_def[0]["uri"] == ex2_root + "/exp2_a.xpp", ex2_def
        assert ex2_def[0]["range"]["start"]["line"] == 4, ex2_def
        ex2_hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ex2_main_uri}, "position": pos})
        hv = ex2_hov["contents"]["value"]
        assert "exp2Aether::memory::c::seven" in hv and "public" in hv, hv
        ex2_refs, _ = c.request("textDocument/references", {
            "textDocument": {"uri": ex2_main_uri}, "position": pos,
            "context": {"includeDeclaration": True},
        })
        assert any(r["uri"] == ex2_root + "/exp2_a.xpp" for r in ex2_refs), ex2_refs
        assert any(r["uri"] == ex2_main_uri for r in ex2_refs), ex2_refs
        pos_priv = byte_pos(ex2_main, "secret")
        priv_def, _ = c.request("textDocument/definition", {"textDocument": {"uri": ex2_main_uri}, "position": pos_priv})
        assert not priv_def, priv_def
        priv_hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ex2_main_uri}, "position": pos_priv})
        assert priv_hov is None, priv_hov
        # Completion through transitive alias hides private members.
        comp_src = ex2_main.replace("exp2Top::memory::c::seven()", "exp2Top::memory::c::")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ex2_main_uri, "version": 2}, "contentChanges": [{"text": comp_src}]})
        c.wait_notification("textDocument/publishDiagnostics")
        cpos = byte_pos(comp_src, "exp2Top::memory::c::", 0, len("exp2Top::memory::c::"))
        comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": ex2_main_uri}, "position": cpos})
        labels = {it["label"] for it in comp["items"]}
        assert "seven" in labels and "secret" not in labels, labels
        # Completion at the alias owner includes the exported module alias.
        comp_src2 = ex2_main.replace("exp2Top::memory::c::seven()", "exp2Top::")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ex2_main_uri, "version": 3}, "contentChanges": [{"text": comp_src2}]})
        c.wait_notification("textDocument/publishDiagnostics")
        cpos2 = byte_pos(comp_src2, "exp2Top::", 0, len("exp2Top::"))
        comp2, _ = c.request("textDocument/completion", {"textDocument": {"uri": ex2_main_uri}, "position": cpos2})
        labels2 = {it["label"] for it in comp2["items"]}
        assert "memory" in labels2, labels2
        # Cycle: exp2CycA::m reaches the real exp2CycReal::m and terminates.
        pos_z = byte_pos(ex2_main, "z()")
        cyc_def, _ = c.request("textDocument/definition", {"textDocument": {"uri": ex2_main_uri}, "position": pos_z})
        assert cyc_def and cyc_def[0]["uri"] == ex2_root + "/cyc_real.xpp", cyc_def
        cyc_hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ex2_main_uri}, "position": pos_z})
        assert cyc_hov and "exp2CycReal::m::z" in cyc_hov["contents"]["value"], cyc_hov
        cyc_comp_src = ex2_main.replace("exp2CycA::m::z()", "exp2CycA::m::")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ex2_main_uri, "version": 4}, "contentChanges": [{"text": cyc_comp_src}]})
        c.wait_notification("textDocument/publishDiagnostics")
        cpos3 = byte_pos(cyc_comp_src, "exp2CycA::m::", 0, len("exp2CycA::m::"))
        comp3, _ = c.request("textDocument/completion", {"textDocument": {"uri": ex2_main_uri}, "position": cpos3})
        labels3 = {it["label"] for it in comp3["items"]}
        assert "z" in labels3, labels3
        for fi in range(0, len(ex2_files), 2):
            c.notify("textDocument/didClose", {"textDocument": {"uri": ex2_files[fi]}})
            c.wait_notification("textDocument/publishDiagnostics")

        # Deep export chains have no small depth cap.
        deep_root = "file:///tmp/xpp_export_lsp_deep"
        deep_uris = []
        deep_srcs = []
        deep_uris.append(deep_root + "/chain0.xpp")
        deep_srcs.append(
            "export module chain0 {\n"
            "    @static_root: true;\n"
            "    pub module leaf { pub i32 deep() { return 1; }; };\n"
            "};\n"
        )
        for i in range(1, 21):
            deep_uris.append(deep_root + f"/chain{i}.xpp")
            deep_srcs.append(
                f"export module chain{i} {{\n"
                "    @static_root: true;\n"
                f"    export chain{i - 1}::leaf;\n"
                "};\n"
            )
        deep_main = '@static_include: ["chain0.xpp"];\ni32 main() { return chain20::leaf::deep(); };\n'
        deep_uris.append(deep_root + "/main.xpp")
        deep_srcs.append(deep_main)
        for u, t in zip(deep_uris, deep_srcs):
            c.notify("textDocument/didOpen", {"textDocument": {"uri": u, "languageId": "xpp", "version": 1, "text": t}})
            c.wait_notification("textDocument/publishDiagnostics")
        deep_pos = byte_pos(deep_main, "deep")
        deep_def, _ = c.request("textDocument/definition", {"textDocument": {"uri": deep_uris[-1]}, "position": deep_pos})
        assert deep_def and deep_def[0]["uri"] == deep_root + "/chain0.xpp", deep_def
        for u in deep_uris:
            c.notify("textDocument/didClose", {"textDocument": {"uri": u}})
            c.wait_notification("textDocument/publishDiagnostics")

        # An unresolved export cycle reports one error at the closing export.
        cyc_root = "file:///tmp/xpp_export_lsp_cycle"
        cyc_a_uri = cyc_root + "/a.xpp"
        cyc_b_uri = cyc_root + "/b.xpp"
        cyc_a_src = "export module zcycA {\n    @static_root: true;\n    export zcycB::m;\n};\n"
        cyc_b_src = "export module zcycB {\n    @static_root: true;\n    export zcycA::m;\n};\n"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": cyc_a_uri, "languageId": "xpp", "version": 1, "text": cyc_a_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        c.notify("textDocument/didOpen", {"textDocument": {"uri": cyc_b_uri, "languageId": "xpp", "version": 1, "text": cyc_b_src}})
        cyc_b_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        cyc_errors = [d for d in cyc_b_diag if d.get("message") == "cyclic export chain"]
        assert len(cyc_errors) == 1, cyc_b_diag
        assert cyc_errors[0]["range"]["start"]["line"] == 2, cyc_errors[0]
        assert cyc_errors[0]["range"]["start"]["character"] == 4, cyc_errors[0]
        cyc_report, _ = c.request("textDocument/diagnostic", {"textDocument": {"uri": cyc_b_uri}})
        cyc_items = [d for d in cyc_report.get("items", []) if d.get("message") == "cyclic export chain"]
        assert len(cyc_items) == 1, cyc_report
        for u in (cyc_a_uri, cyc_b_uri):
            c.notify("textDocument/didClose", {"textDocument": {"uri": u}})
            c.wait_notification("textDocument/publishDiagnostics")

        # Block traits parse/index/complete in every body and format without colons.
        bt_src = (
            "export module exp2Bt {\n"
            "    @static_root: true;\n"
            "    public {\n"
            "        pub i32 one() { return 1; };\n"
            "    };\n"
            "    namespace ns {\n"
            "        public { pub i32 two() { return 2; }; };\n"
            "    };\n"
            "    pub struct S {\n"
            "        public {\n"
            "            u32 x;\n"
            "        };\n"
            "    };\n"
            "    pub extension E {\n"
            "        required { i32 need(); };\n"
            "        provided { i32 give() { return 3; }; };\n"
            "        defined { i32 own() { return 4; }; };\n"
            "    };\n"
            "};\n"
        )
        bt_uri = "file:///tmp/xpp_block_traits_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": bt_uri, "languageId": "xpp", "version": 1, "text": bt_src}})
        bt_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        assert not any(d.get("severity") == 1 for d in bt_diag), bt_diag
        bt_syms, _ = c.request("textDocument/documentSymbol", {"textDocument": {"uri": bt_uri}})
        bt_names = {s["name"] for s in flatten_symbols(bt_syms)}
        for want in ("one", "two", "S", "x", "E", "need", "give", "own"):
            assert want in bt_names, (want, bt_names)
        for line_kw in ("export module exp2Bt {", "namespace ns {", "pub struct S {", "pub extension E {"):
            lp = byte_pos(bt_src, line_kw, 0, len(line_kw))
            kc, _ = c.request("textDocument/completion", {"textDocument": {"uri": bt_uri}, "position": lp})
            klabels = {it["label"] for it in kc["items"]}
            for kw in ("public", "required", "provided", "defined"):
                assert kw in klabels, (line_kw, kw, klabels)
        bt_fmt, _ = c.request("textDocument/formatting", {"textDocument": {"uri": bt_uri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert bt_fmt and "public {" in bt_fmt[0]["newText"] and "required {" in bt_fmt[0]["newText"], bt_fmt
        assert "provided {" in bt_fmt[0]["newText"] and "defined {" in bt_fmt[0]["newText"], bt_fmt
        assert "public:" not in bt_fmt[0]["newText"] and "require:" not in bt_fmt[0]["newText"], bt_fmt
        c.notify("textDocument/didClose", {"textDocument": {"uri": bt_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Block-trait completion is filtered by context and has no colons.
        bc_src = (
            "export module exp2Bc {\n"
            "    @static_root: true;\n"
            "    pub i32 probe(i32 x) {\n"
            "        return pu;\n"
            "    };\n"
            "};\n"
        )
        bc_uri = "file:///tmp/xpp_block_traits_context_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": bc_uri, "languageId": "xpp", "version": 1, "text": bc_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        body_comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": bc_uri}, "position": byte_pos(bc_src, "exp2Bc {", 0, len("exp2Bc {"))})
        body_labels = {it["label"] for it in body_comp["items"]}
        for kw in ("public", "required", "provided", "defined"):
            assert kw in body_labels, (kw, body_labels)
        expr_comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": bc_uri}, "position": byte_pos(bc_src, "return pu", 0, len("return pu"))})
        expr_labels = {it["label"] for it in expr_comp["items"]}
        for kw in ("public", "required", "provided", "defined"):
            assert kw not in expr_labels, (kw, expr_labels)
        arg_src = bc_src.replace("return pu;", "return probe(public);")
        c.notify("textDocument/didChange", {"textDocument": {"uri": bc_uri, "version": 2}, "contentChanges": [{"text": arg_src}]})
        c.wait_notification("textDocument/publishDiagnostics")
        arg_comp, _ = c.request("textDocument/completion", {"textDocument": {"uri": bc_uri}, "position": byte_pos(arg_src, "probe(public", 0, len("probe(public"))})
        arg_labels = {it["label"] for it in arg_comp["items"]}
        assert "public" not in arg_labels, arg_labels
        c.notify("textDocument/didClose", {"textDocument": {"uri": bc_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Formatter rewrites old colon labels to block traits.
        old_src = (
            "export module exp2Old {\n"
            "    @static_root: true;\n"
            "    pub struct S {\n"
            "        public:\n"
            "            u32 x;\n"
            "        private:\n"
            "            u32 y;\n"
            "    };\n"
            "    pub extension E {\n"
            "        require:\n"
            "            i32 need();\n"
            "        provide:\n"
            "            i32 give() { return 3; };\n"
            "        define:\n"
            "            i32 own() { return 4; };\n"
            "    };\n"
            "};\n"
        )
        old_uri = "file:///tmp/xpp_block_traits_old_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": old_uri, "languageId": "xpp", "version": 1, "text": old_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        old_fmt, _ = c.request("textDocument/formatting", {"textDocument": {"uri": old_uri}, "options": {"tabSize": 4, "insertSpaces": True}})
        assert old_fmt and old_fmt[0]["newText"], old_fmt
        fmt_text = old_fmt[0]["newText"]
        for kw in ("public {", "required {", "provided {", "defined {"):
            assert kw in fmt_text, (kw, fmt_text)
        for old_kw in ("public:", "private:", "require:", "provide:", "define:"):
            assert old_kw not in fmt_text, (old_kw, fmt_text)
        c.notify("textDocument/didClose", {"textDocument": {"uri": old_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        test_block_trait_body_completion(c)
        test_old_colon_form_no_keyword_completion(c)
        test_doc_comment_formatting(c)

        # Comptime type declarations, legacy and bare type-function calls.
        ct_src = (
            "comptime type GetFirstType<Ts: type[]>() { return Ts[0]; };\n"
            "comptime type Identity<T>() { return T; };\n"
            "enum exp2Err { OOM };\n"
            "pub extension exp2AllocExt {\n"
            "    required {\n"
            "        comptime type PtrT();\n"
            "        Result<PtrT, exp2Err> allocate(usize amount);\n"
            "        Result<PtrT(), exp2Err> allocate_old(usize amount);\n"
            "    };\n"
            "};\n"
            "struct exp2Holder {\n"
            "    GetFirstType<u32, f64> value;\n"
            "    GetFirstType<f32, f64> other;\n"
            "    Identity<u8> small;\n"
            "};\n"
        )
        ct_uri = "file:///tmp/xpp_comptime_type_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": ct_uri, "languageId": "xpp", "version": 1, "text": ct_src}})
        ct_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        assert not any(d.get("severity") == 1 for d in ct_diag), ct_diag
        # Bare use in a later signature and legacy `()` both jump to the required declaration.
        for needle, occ in (("PtrT,", 0), ("PtrT()", 0)):
            ppos = byte_pos(ct_src, needle, occ, 0)
            cdef, _ = c.request("textDocument/definition", {"textDocument": {"uri": ct_uri}, "position": ppos})
            assert cdef and cdef[0]["range"]["start"]["line"] == 5, (needle, cdef)
        cdecl, _ = c.request("textDocument/hover", {"textDocument": {"uri": ct_uri}, "position": byte_pos(ct_src, "allocate(", 0, 0)})
        assert cdecl and "Result<PtrT, exp2Err> allocate" in cdecl["contents"]["value"], cdecl
        # Type-returning comptime function in type position: bare and legacy `()`.
        for needle, expect, defline in (("GetFirstType<u32, f64>", "u32", 0), ("GetFirstType<f32, f64>", "f32", 0), ("Identity<u8>", "u8", 1)):
            gpos = byte_pos(ct_src, needle, 0, 0)
            gdef, _ = c.request("textDocument/definition", {"textDocument": {"uri": ct_uri}, "position": gpos})
            assert gdef and gdef[0]["range"]["start"]["line"] == defline, (needle, gdef)
            ghov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ct_uri}, "position": gpos})
            assert ghov and ("\n\n**Resolves to:** `" + expect + "`") in ghov["contents"]["value"], (needle, ghov)
        legacy_src = ct_src.replace("Identity<u8> small;", "Identity<u8>() legacy;")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ct_uri, "version": 2}, "contentChanges": [{"text": legacy_src}]})
        c.wait_notification("textDocument/publishDiagnostics")
        lpos = byte_pos(legacy_src, "Identity<u8>()", 0, 0)
        ldef, _ = c.request("textDocument/definition", {"textDocument": {"uri": ct_uri}, "position": lpos})
        assert ldef and ldef[0]["range"]["start"]["line"] == 1, ldef
        lhov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ct_uri}, "position": lpos})
        assert lhov and "\n\n**Resolves to:** `u8`" in lhov["contents"]["value"], lhov
        c.notify("textDocument/didClose", {"textDocument": {"uri": ct_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Comptime hover evaluates branches, switch, loops and nested calls.
        ch_src = (
            "comptime type Helper<T>() { return T; };\n"
            "comptime type IfPick<T>() { if true { return Helper<T>(); } else { return f64; }; };\n"
            "comptime type SwitchPick<T>() { switch T { u32: { return u32; }; default: { return f32; }; }; };\n"
            "comptime type LoopPick<T>() { let i = 0; while i < 2 { i = i + 1; }; return T; };\n"
            "comptime type ForPick<T>() { for (let i = 0; i < 2; i = i + 1) { }; return T; };\n"
            "comptime type CannotPick<T>() { return UnknownTypeFn<T>(); };\n"
            "struct chHolder {\n"
            "    IfPick<u8> a;\n"
            "    SwitchPick<u32> b;\n"
            "    SwitchPick<u8> c;\n"
            "    LoopPick<u8> d;\n"
            "    ForPick<u8> e;\n"
            "    CannotPick<u8> f;\n"
            "};\n"
        )
        ch_uri = "file:///tmp/xpp_comptime_hover_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": ch_uri, "languageId": "xpp", "version": 1, "text": ch_src}})
        ch_diag = c.wait_notification("textDocument/publishDiagnostics").get("diagnostics", [])
        assert all(d.get("code") == "E4004" for d in ch_diag if d.get("severity") == 1), ch_diag
        for needle, expect in (("IfPick<u8>", "u8"), ("SwitchPick<u32>", "u32"), ("SwitchPick<u8>", "f32"), ("LoopPick<u8>", "u8"), ("ForPick<u8>", "u8")):
            hp, _ = c.request("textDocument/hover", {"textDocument": {"uri": ch_uri}, "position": byte_pos(ch_src, needle, 0, 0)})
            assert hp and ("**Resolves to:** `" + expect + "`") in hp["contents"]["value"], (needle, hp)
        unknown_hp, _ = c.request("textDocument/hover", {"textDocument": {"uri": ch_uri}, "position": byte_pos(ch_src, "CannotPick<u8>", 0, 0)})
        assert unknown_hp and "Comptime result is unknown" in unknown_hp["contents"]["value"], unknown_hp
        c.notify("textDocument/didClose", {"textDocument": {"uri": ch_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        # Type receivers resolve to members through comptime aliases and block traits.
        ty_src = (
            "struct MyType {\n"
            "    public { i32 alpha; };\n"
            "    required { i32 beta(); };\n"
            "    defined { i32 gamma() { return 3; }; };\n"
            "    provided { i32 delta() { return 4; }; };\n"
            "};\n"
            "comptime type PtrT() { return MyType; };\n"
            "i32 use(PtrT p) { return p.alpha; };\n"
        )
        ty_uri = "file:///tmp/xpp_type_members_lsp.xpp"
        c.notify("textDocument/didOpen", {"textDocument": {"uri": ty_uri, "languageId": "xpp", "version": 1, "text": ty_src}})
        c.wait_notification("textDocument/publishDiagnostics")
        for recv in ("MyType", "PtrT"):
            probe_src = ty_src.replace("return p.alpha;", "return " + recv + ".;")
            c.notify("textDocument/didChange", {"textDocument": {"uri": ty_uri, "version": 2}, "contentChanges": [{"text": probe_src}]})
            c.wait_notification("textDocument/publishDiagnostics")
            cp, _ = c.request("textDocument/completion", {"textDocument": {"uri": ty_uri}, "position": byte_pos(probe_src, recv + ".", 0, len(recv) + 1)})
            labels = {it["label"] for it in cp["items"]}
            for m in ("alpha", "beta", "gamma", "delta"):
                assert m in labels, (recv, labels)
            c.notify("textDocument/didChange", {"textDocument": {"uri": ty_uri, "version": 3}, "contentChanges": [{"text": ty_src}]})
            c.wait_notification("textDocument/publishDiagnostics")
        p_hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ty_uri}, "position": byte_pos(ty_src, "p.alpha", 0, 2)})
        assert p_hov and "alpha" in p_hov["contents"]["value"], p_hov
        alias_src = ty_src.replace("return p.alpha;", "return PtrT.alpha;")
        c.notify("textDocument/didChange", {"textDocument": {"uri": ty_uri, "version": 4}, "contentChanges": [{"text": alias_src}]})
        c.wait_notification("textDocument/publishDiagnostics")
        a_hov, _ = c.request("textDocument/hover", {"textDocument": {"uri": ty_uri}, "position": byte_pos(alias_src, "PtrT.alpha", 0, 5)})
        assert a_hov and "alpha" in a_hov["contents"]["value"], a_hov
        c.notify("textDocument/didClose", {"textDocument": {"uri": ty_uri}})
        c.wait_notification("textDocument/publishDiagnostics")

        shutdown, _ = c.request("shutdown", {})
        assert shutdown is None
        # Request after shutdown returns -32600.
        rid = c.next_id
        c.next_id += 1
        c.send({"jsonrpc": "2.0", "id": rid, "method": "textDocument/hover", "params": {"textDocument": {"uri": uri}, "position": {"line": 0, "character": 0}}})
        es = c.read()
        assert es.get("id") == rid and es.get("error", {}).get("code") == -32600, es
        c.notify("exit", {})
        rc = c.proc.wait(timeout=5)
        assert rc == 0, rc
        stderr = c.proc.stderr.read().decode("utf-8", "replace")
        assert stderr == "", f"unexpected stderr: {stderr!r}"
    except Exception:
        try:
            c.proc.kill()
        except Exception:
            pass
        raise
    test_library_include_resolution()
    test_library_missing_pin_e3008()
    test_formatting_parity_and_edges()
    test_extension_doc_fallback()
    test_amendments_lsp_features()
    test_compiler_diagnostics()
    print("PASS lsp features")
    return 0


if __name__ == "__main__":
    sys.exit(main())

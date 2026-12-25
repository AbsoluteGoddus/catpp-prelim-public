#!/usr/bin/env python3
"""Deterministic mutation fuzzer for Cat++ generated programs.

Usage: python3 stress/fuzz/fuzz.py [--count N] [--seed N] [--start N] [--jobs N] [--keep]
Default: 2000 mutants starting at mutant id 1.
One-command repro for mutant N:
    bash stress/fuzz/run.sh --seed N --count 1
"""
import argparse
import concurrent.futures
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATPP = "./build/catpp.exe"
GEN = "./build/.gen/gen.exe"
FUZZ_ROOT = Path("build/.fuzz")

# Codes from code/v0/shared/token.xpp diag_code_cstr.
CATALOG = set()
for lo, hi in [
    (1001, 1005), (2001, 2009), (3001, 3007), (4001, 4028),
    (10001, 10013),
]:
    for n in range(lo, hi + 1):
        CATALOG.add(f"E{n}" if n < 10000 else f"R{n - 9000}")
CATALOG.update({"E3010", "W1002", "W1003", "R1020", "R1021", "R1022", "R1023", "R1024"})

TYPE_SWAPS = [
    "u8", "u16", "u32", "u64", "usize", "i8", "i16", "i32", "i64",
    "isize", "f32", "f64", "bool", "c8", "void",
]
BOUNDS = {
    "u8": ["0u8", "255u8"],
    "u16": ["0u16", "65535u16"],
    "u32": ["0u32", "4294967295u32"],
    "u64": ["0u64", "18446744073709551615u64"],
    "usize": ["0usize", "18446744073709551615usize"],
    "i8": ["0i8", "127i8"],
    "i16": ["0i16", "32767i16"],
    "i32": ["0i32", "2147483647i32"],
    "i64": ["0i64", "9223372036854775807i64"],
    "isize": ["0isize", "9223372036854775807isize"],
    "": ["0", "2147483647"],
}
MULTI_PUNCT = [
    "=>", "==", "!=", "<=", ">=", "&&", "||", "->", "::", "+=", "-=", "*=",
    "/=", "%=", "&=", "|=", "^=", "++", "--", "<<", ">>", "..",
]


class Token:
    __slots__ = ("start", "end", "text", "kind")

    def __init__(self, start, end, text, kind):
        self.start = start
        self.end = end
        self.text = text
        self.kind = kind


def tokenize(src):
    toks = []
    i = 0
    n = len(src)
    while i < n:
        c = src[i]
        if c in " \t\r\n":
            i += 1
            continue
        if c == "/" and i + 1 < n and src[i + 1] == "/":
            j = src.find("\n", i)
            i = n if j < 0 else j + 1
            continue
        if c == "/" and i + 1 < n and src[i + 1] == "*":
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        if c == '"':
            j = i + 1
            while j < n:
                if src[j] == "\\":
                    j += 2
                    continue
                if src[j] == '"':
                    j += 1
                    break
                j += 1
            toks.append(Token(i, min(j, n), src[i:min(j, n)], "str"))
            i = j
            continue
        if c == "'":
            j = i + 1
            while j < n:
                if src[j] == "\\":
                    j += 2
                    continue
                if src[j] == "'":
                    j += 1
                    break
                j += 1
            toks.append(Token(i, min(j, n), src[i:min(j, n)], "char"))
            i = j
            continue
        if c.isalpha() or c == "_":
            j = i + 1
            while j < n and (src[j].isalnum() or src[j] == "_"):
                j += 1
            toks.append(Token(i, j, src[i:j], "ident"))
            i = j
            continue
        if c.isdigit():
            j = i + 1
            while j < n and (src[j].isalnum() or src[j] == "_"):
                j += 1
            toks.append(Token(i, j, src[i:j], "num"))
            i = j
            continue
        matched = False
        for p in MULTI_PUNCT:
            if src.startswith(p, i):
                toks.append(Token(i, i + len(p), p, "punct"))
                i += len(p)
                matched = True
                break
        if matched:
            continue
        toks.append(Token(i, i + 1, c, "punct"))
        i += 1
    return toks


def gen_seed_for(mid):
    # Spread generator seeds across the default 1..2000 set and beyond.
    return 1 + ((mid * 2654435761) % 4000)


def make_mutation(src, mid):
    """Return (mutated_source, description, kind). Deterministic by mid."""
    import random
    rng = random.Random(mid * 0x9E3779B1 + 0x51ED270B)
    toks = tokenize(src)
    kinds = ["delete-token", "duplicate-token", "swap-type", "int-boundary",
             "remove-semicolon", "cut-block", "empty-string"]
    kind = rng.choice(kinds)
    for _ in range(20):
        if kind == "delete-token" and toks:
            t = rng.choice(toks)
            return src[:t.start] + src[t.end:], f"delete-token:{t.text}", kind
        if kind == "duplicate-token" and toks:
            t = rng.choice(toks)
            return src[:t.end] + t.text + src[t.end:], f"duplicate-token:{t.text}", kind
        if kind == "swap-type":
            cands = [t for t in toks if t.kind == "ident" and t.text in TYPE_SWAPS]
            if cands:
                t = rng.choice(cands)
                other = rng.choice([x for x in TYPE_SWAPS if x != t.text])
                return src[:t.start] + other + src[t.end:], f"swap-type:{t.text}->{other}", kind
        if kind == "int-boundary":
            cands = []
            for t in toks:
                if t.kind != "num":
                    continue
                m = re.fullmatch(r"([0-9]+)([A-Za-z]*)", t.text)
                if not m:
                    continue
                suf = m.group(2)
                if suf in BOUNDS:
                    cands.append((t, suf))
            if cands:
                t, suf = rng.choice(cands)
                repl = rng.choice(BOUNDS[suf])
                return src[:t.start] + repl + src[t.end:], f"int-boundary:{t.text}->{repl}", kind
        if kind == "remove-semicolon":
            cands = [t for t in toks if t.text == ";"]
            if cands:
                t = rng.choice(cands)
                return src[:t.start] + src[t.end:], "remove-semicolon", kind
        if kind == "cut-block":
            pairs = []
            stack = []
            for idx, t in enumerate(toks):
                if t.text == "{":
                    stack.append(idx)
                elif t.text == "}" and stack:
                    op = stack.pop()
                    pairs.append((toks[op], t))
            pairs = [(a, b) for a, b in pairs if b.start > a.end]
            if pairs:
                a, b = rng.choice(pairs)
                midpos = a.end + (b.start - a.end) // 2
                return src[:midpos] + src[b.end:], "cut-block", kind
        if kind == "empty-string":
            cands = [t for t in toks if t.kind == "str"]
            if cands:
                t = rng.choice(cands)
                return src[:t.start] + '""' + src[t.end:], "empty-string", kind
        kind = rng.choice(kinds)
    # Guaranteed fallback.
    if toks:
        t = toks[0]
        return src[:t.start] + src[t.end:], f"delete-token:{t.text}", "delete-token"
    return src, "no-op", "no-op"


def catalog_valid(code):
    return code in CATALOG


def check_diag(obj, reason_prefix=""):
    """Validate one agent diagnostic object. Return error string or ''."""
    code = obj.get("code")
    if not isinstance(code, str) or not catalog_valid(code):
        return f"{reason_prefix}diag-code-not-in-catalog:{code}"
    sev = obj.get("severity")
    if sev not in ("error", "warning"):
        return f"{reason_prefix}diag-bad-severity:{sev}"
    f = obj.get("file")
    if not isinstance(f, str) or not f:
        return f"{reason_prefix}diag-missing-file"
    p = Path(f)
    if not p.is_absolute():
        p = ROOT / p
    if not p.is_file():
        return f"{reason_prefix}diag-file-not-real:{f}"
    line = obj.get("line")
    col = obj.get("col")
    start = obj.get("start")
    end = obj.get("end")
    if not all(isinstance(x, int) for x in (line, col, start, end)):
        return f"{reason_prefix}diag-missing-position:{f}"
    try:
        data = p.read_bytes()
    except OSError:
        return f"{reason_prefix}diag-file-unreadable:{f}"
    if line < 1 or col < 1:
        return f"{reason_prefix}diag-bad-line-col:{line}:{col}"
    if start < 0 or end < start or end > len(data) or start > len(data):
        return f"{reason_prefix}diag-span-outside-source:{start}-{end}/{len(data)}"
    line_starts = [0]
    for i, b in enumerate(data):
        if b == 10:
            line_starts.append(i + 1)
    if line > len(line_starts):
        return f"{reason_prefix}diag-line-outside-file:{line}/{len(line_starts)}"
    ls = line_starts[line - 1]
    le = line_starts[line] if line < len(line_starts) else len(data)
    if le > ls and le <= len(data) and data[le - 1:le] == b"\n":
        le -= 1
        if le > ls and data[le - 1:le] == b"\r":
            le -= 1
    if ls + col - 1 > len(data) or ls + col - 1 > le:
        return f"{reason_prefix}diag-col-outside-line:{line}:{col}"
    if start != ls + col - 1:
        return f"{reason_prefix}diag-location-mismatch:line{line}col{col}start{start}want{ls + col - 1}"
    return ""


def parse_diags(stderr_text):
    diags = []
    bad_json = False
    for line in stderr_text.splitlines():
        s = line.strip()
        if not s:
            continue
        if s.startswith("{"):
            try:
                o = json.loads(s)
            except Exception:
                bad_json = True
                continue
            if isinstance(o, dict) and "code" in o:
                diags.append(o)
    return diags, bad_json


CRASH_RE = re.compile(
    r"panic|segmentation fault|access violation|aborted|assertion|assertion failed|"
    r"stack overflow|internal compiler error|e9999|signal \d+|0xc0000005|"
    r"unhandled exception|fatal error",
    re.IGNORECASE,
)


def run_backend(args):
    script = "ulimit -v 2097152 2>/dev/null || true; exec timeout 10 " + " ".join(shlex.quote(a) for a in args)
    try:
        cp = subprocess.run(["bash", "-c", script], cwd=str(ROOT), stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, timeout=20)
        return cp.returncode, cp.stdout, cp.stderr, False
    except subprocess.TimeoutExpired:
        return 124, b"", b"", True


def validate_mutant(mid, keep=False):
    FUZZ_ROOT.mkdir(parents=True, exist_ok=True)
    case_dir = FUZZ_ROOT / f"m{mid}"
    if case_dir.exists():
        shutil.rmtree(case_dir)
    case_dir.mkdir(parents=True)

    # Pick a deterministic lightweight generator program (sandbox_env uses a
    # runtime directory keyed to build/.gen, so use other seeds for mutation).
    gs = gen_seed_for(mid)
    for _ in range(4000):
        gp = subprocess.run([GEN, str(gs), str(case_dir)], cwd=str(ROOT),
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if gp.returncode != 0:
            return mid, gs, False, f"generator-exit-{gp.returncode}", "", False
        src = gp.stdout.decode("utf-8", "replace")
        if "features=" not in src.splitlines()[0] or "sandbox_env" not in src.splitlines()[0]:
            break
        gs += 1
    else:
        return mid, gs, False, "no-lightweight-generator-seed", "", False
    # gen.exe writes aux files based on the seed value; rewrite aux name if we
    # advanced from the first candidate.
    first_line = src.splitlines()[0]
    if "multifile" in first_line:
        aux = case_dir / f"gen_aux_{gs}.xpp"
        if not aux.exists():
            # Regenerate directly with the chosen seed so aux matches exactly.
            for f in list(case_dir.glob("gen_aux_*.xpp")):
                f.unlink()
            gp2 = subprocess.run([GEN, str(gs), str(case_dir)], cwd=str(ROOT),
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            src = gp2.stdout.decode("utf-8", "replace")
    (case_dir / "original.xpp").write_text(src, encoding="utf-8", newline="\n")
    mut, desc, kind = make_mutation(src, mid)
    (case_dir / "mutant.xpp").write_text(mut, encoding="utf-8", newline="\n")
    rel_src = str((case_dir / "mutant.xpp").as_posix())

    irc, iout, ierr, itimeout = run_backend([CATPP, rel_src, "--interp", "--dFormat=agent"])
    crc, cout, cerr, ctimeout = run_backend([CATPP, rel_src, "-g", "AetherC", "--run", "--dFormat=agent"])

    def cleanup():
        for pat in ("*.c", "*.exe", "*.tokens.txt", "*.ast.txt"):
            for f in case_dir.glob(pat):
                try:
                    f.unlink()
                except OSError:
                    pass
        if not keep:
            shutil.rmtree(case_dir, ignore_errors=True)

    reason = ""
    if itimeout or ctimeout or irc == 124 or crc == 124:
        reason = "hang-over-10s"
    if not reason and (irc < 0 or irc > 255):
        reason = f"interp-abnormal-exit:{irc}"
    if not reason and (crc < 0 or crc > 255):
        reason = f"codegen-abnormal-exit:{crc}"
    istr = ierr.decode("utf-8", "replace")
    cstr = cerr.decode("utf-8", "replace")
    if not reason and (CRASH_RE.search(istr) or CRASH_RE.search(cstr)):
        # Allow the ordinary word "panic" only if no JSON diag accompanies it?
        if not (parse_diags(istr)[0] or parse_diags(cstr)[0]):
            reason = "crash-or-panic"
    idiags, ibad = parse_diags(istr)
    cdiags, cbad = parse_diags(cstr)
    if not reason and (ibad or cbad):
        reason = "malformed-diagnostic"
    if not reason:
        for label, diags in (("i", idiags), ("c", cdiags)):
            for d in diags:
                err = check_diag(d, label + "-")
                if err:
                    reason = err
                    break
            if reason:
                break
    def extra_stderr(text):
        rest = []
        for line in text.splitlines():
            st = line.strip()
            if not st:
                continue
            if st.startswith("{"):
                continue
            rest.append(st)
        return "\n".join(rest)
    if not reason:
        ix = extra_stderr(istr)
        cx = extra_stderr(cstr)
        if ix:
            reason = "interp-stderr-without-catalog-diag"
        elif cx:
            reason = "codegen-stderr-without-catalog-diag"
    if not reason:
        ihaserr = any(d.get("severity") == "error" for d in idiags)
        chaserr = any(d.get("severity") == "error" for d in cdiags)
        if ihaserr != chaserr:
            reason = f"backend-diagnostic-diff:interp={ihaserr},codegen={chaserr}"
        elif irc != crc:
            reason = f"backend-difference:interp={irc},codegen={crc}"
        else:
            inorm = iout.replace(b"\r\n", b"\n")
            cnorm = cout.replace(b"\r\n", b"\n")
            if inorm != cnorm:
                reason = "backend-stdout-diff"
    if reason:
        (case_dir / "failure.txt").write_text(
            f"mutant={mid}\ngen_seed={gs}\nmutation={desc}\nkind={kind}\nreason={reason}\n"
            f"interp_rc={irc}\ncodegen_rc={crc}\n"
            f"--- interp stderr ---\n{istr}\n--- codegen stderr ---\n{cstr}\n",
            encoding="utf-8")
        # Keep failure artifacts regardless of --keep.
        return mid, gs, False, reason, desc, True
    cleanup()
    return mid, gs, True, "", desc, False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=2000)
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--start", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--keep", action="store_true")
    args = ap.parse_args()
    if args.seed is not None:
        args.start = args.seed
        if "--count" not in sys.argv:
            args.count = 1
    if not Path(ROOT / CATPP).exists():
        print("fuzz: build/catpp.exe missing; run bash build.sh", file=sys.stderr)
        return 2
    gen_src = ROOT / "stress/gen/gen.c"
    gen_exe = ROOT / GEN
    if not gen_exe.exists() or gen_src.stat().st_mtime > gen_exe.stat().st_mtime:
        cp = subprocess.run(["gcc", "-O2", "-o", str(gen_exe), str(gen_src)],
                            cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if cp.returncode != 0:
            print(cp.stderr.decode("utf-8", "replace"), file=sys.stderr)
            return 2
    FUZZ_ROOT.mkdir(parents=True, exist_ok=True)
    if Path(ROOT / FUZZ_ROOT / "run.log").exists() and args.start == 1:
        try:
            (ROOT / FUZZ_ROOT / "run.log").unlink()
        except OSError:
            pass
    mids = list(range(args.start, args.start + args.count))
    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futs = {ex.submit(validate_mutant, mid, args.keep): mid for mid in mids}
        for fut in concurrent.futures.as_completed(futs):
            mid = futs[fut]
            try:
                r = fut.result()
            except Exception as e:
                r = (mid, 0, False, f"worker-exception:{e}", "", True)
            results.append(r)
            m, gs, ok, reason, desc, kept = r
            if ok:
                line = f"PASS mutant={m} gen_seed={gs} mutation={desc}"
            else:
                line = (f"FAIL mutant={m} gen_seed={gs} mutation={desc} reason={reason} "
                        f"repro=bash stress/fuzz/run.sh --seed {m} --count 1")
            print(line, flush=True)
    results.sort(key=lambda x: x[0])
    log = ROOT / FUZZ_ROOT / "run.log"
    with log.open("w", encoding="utf-8", newline="\n") as f:
        for m, gs, ok, reason, desc, kept in results:
            if ok:
                f.write(f"PASS mutant={m} gen_seed={gs} mutation={desc}\n")
            else:
                f.write(f"FAIL mutant={m} gen_seed={gs} mutation={desc} reason={reason} "
                        f"repro=bash stress/fuzz/run.sh --seed {m} --count 1\n")
    with (ROOT / FUZZ_ROOT / "seeds.log").open("w", encoding="utf-8", newline="\n") as f:
        for m, gs, ok, reason, desc, kept in results:
            f.write(f"{m} gen_seed={gs} mutation={desc}\n")
    failures = [(m, gs, reason, desc) for m, gs, ok, reason, desc, kept in results if not ok]
    pass_n = len(results) - len(failures)
    print(f"fuzz: total={len(results)} pass={pass_n} fail={len(failures)}")
    if failures:
        for m, gs, reason, desc in failures[:40]:
            print(f"FAIL mutant={m} gen_seed={gs} mutation={desc} reason={reason} "
                  f"repro=bash stress/fuzz/run.sh --seed {m} --count 1")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env bash
# Tests for task 28 step 3 commands: test, fmt, lint, doc, guide, bench, repl.
# Everything runs in a temporary folder.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CATPP="${CATPP:-$ROOT/build/catpp.exe}"
if [ ! -x "$CATPP" ]; then
    echo "missing $CATPP; run bash build.sh first" >&2
    exit 2
fi

WORK="$(mktemp -d 2>/dev/null || mktemp -d -t catpp_step3)"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
WORK_W="$(cd "$WORK" && pwd -W 2>/dev/null)"
if [ -z "$WORK_W" ]; then WORK_W="$(cd "$WORK" && pwd)"; fi
WORK_W="$(printf '%s' "$WORK_W" | tr -d '\n\r')"

pass=0
fail=0
ok() { pass=$((pass + 1)); printf 'PASS %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf 'FAIL %s: %s\n' "$1" "$2"; }
expect_rc() { # name expected actual
    if [ "$3" -eq "$2" ]; then ok "$1"; else bad "$1" "exit $3, expected $2"; fi
}
expect_contains() { # name file needle
    if grep -Fq -- "$3" "$2"; then ok "$1"; else bad "$1" "missing '$3' in $2"; fi
}
expect_empty() { # name file
    if [ ! -s "$2" ]; then ok "$1"; else bad "$1" "expected empty $2"; fi
}
expect_lacks() { # name file needle
    if grep -Fq -- "$3" "$2"; then bad "$1" "found '$3' in $2"; else ok "$1"; fi
}

mkdir -p "$WORK/empty"
cd "$WORK/empty"

# ---------------------------------------------------------------- test
"$CATPP" test >t_nofile.out 2>t_nofile.err; rc=$?
expect_rc "test no file is usage error" 2 "$rc"
expect_contains "test no file message" t_nofile.err "no input file given"

cat > pass.xpp <<'EOF'
#test
i32 test_one() { return 0; };
#test
i32 test_two() { return 0; };
i32 main() { return 0; };
EOF
"$CATPP" test pass.xpp >t_pass.out 2>t_pass.err; rc=$?
expect_rc "test pass exits 0" 0 "$rc"
expect_contains "test pass counts" t_pass.out "test result: 2 passed, 0 failed"

cat > fail.xpp <<'EOF'
#test
i32 test_ok() { return 0; };
#test
i32 test_bad() { return 3; };
i32 main() { return 0; };
EOF
"$CATPP" test fail.xpp >t_fail.out 2>t_fail.err; rc=$?
expect_rc "test failure exits 1" 1 "$rc"
expect_contains "test failure line" t_fail.out "test test_bad ... failed (returned 3)"
expect_contains "test failure counts" t_fail.out "1 passed, 1 failed"

cat > none.xpp <<'EOF'
i32 main() { return 0; };
EOF
"$CATPP" test none.xpp >t_none.out 2>t_none.err; rc=$?
expect_rc "test no tests exits 1" 1 "$rc"
expect_contains "test no tests message" t_none.out "no tests found"

cat > param.xpp <<'EOF'
#test
i32 test_param(i32 x) { return 0; };
i32 main() { return 0; };
EOF
"$CATPP" test param.xpp >t_param.out 2>t_param.err; rc=$?
expect_rc "test parameter test exits 1" 1 "$rc"
expect_contains "test parameter message" t_param.out "must take no parameters"

"$CATPP" test missing.xpp >t_missing.out 2>t_missing.err; rc=$?
expect_rc "test missing file exits 1" 1 "$rc"
expect_contains "test missing message" t_missing.err "cannot read file"

# ---------------------------------------------------------------- amendment 003 hints and tests
cat > hint_ok.xpp <<'EOF'
#packed
struct Header { u8 tag; u32 length; };
#test("header size")
void header_size() {
    if sizeof(Header) != 5 { trap(); };
    if alignof(Header) != 1 { trap(); };
};
i32 main() { return 0; };
EOF
"$CATPP" test --no-cache hint_ok.xpp >th_ok.out 2>th_ok.err; rc=$?
expect_rc "packed hint test exits 0" 0 "$rc"
expect_contains "packed hint size line" th_ok.out "test header size ... passed"

printf '#bogus\nstruct S { i32 x; };\ni32 main() { return 0; };\n' > hint_unknown.xpp
"$CATPP" check hint_unknown.xpp >th_u.out 2>th_u.err; rc=$?
expect_rc "unknown item hint exits 1" 1 "$rc"
expect_contains "unknown item hint message" th_u.err "unknown item hint"

printf '#packed(1)\nstruct S { i32 x; };\ni32 main() { return 0; };\n' > hint_args.xpp
"$CATPP" check hint_args.xpp >th_a.out 2>th_a.err; rc=$?
expect_rc "bad hint arguments exits 1" 1 "$rc"
expect_contains "bad hint arguments message" th_a.err "takes no arguments"

printf '@test;\nvoid t() { };\ni32 main() { return 0; };\n' > hint_old.xpp
"$CATPP" check hint_old.xpp >th_o.out 2>th_o.err; rc=$?
expect_rc "old @test setting exits 1" 1 "$rc"
expect_contains "old @test message" th_o.err "write \`#test\`"

cat > deps.xpp <<'EOF'
#test("first")
void first() { };
#test("second", ["first"])
void second() { };
#test(["first", "second"])
void third() { };
i32 main() { return 0; };
EOF
"$CATPP" test --no-cache deps.xpp >td.out 2>td.err; rc=$?
expect_rc "named tests with preconditions exit 0" 0 "$rc"
if [ "$(head -n 1 td.out)" = "test first ... passed" ]; then ok "precondition runs first"; else bad "precondition runs first" "$(head -n 1 td.out)"; fi
expect_contains "second test passed" td.out "test second ... passed"
expect_contains "third test passed" td.out "test third ... passed"

cat > dup.xpp <<'EOF'
#test("same")
void a() { };
#test("same")
void b() { };
i32 main() { return 0; };
EOF
"$CATPP" test --no-cache dup.xpp >tdup.out 2>tdup.err; rc=$?
expect_rc "duplicate test name exits 1" 1 "$rc"
expect_contains "duplicate test name message" tdup.err "duplicate test name"

printf '#test("x", ["nope"])\nvoid t() { };\ni32 main() { return 0; };\n' > unk.xpp
"$CATPP" test --no-cache unk.xpp >tunk.out 2>tunk.err; rc=$?
expect_rc "unknown precondition exits 1" 1 "$rc"
expect_contains "unknown precondition message" tunk.err "unknown precondition"

cat > cyc.xpp <<'EOF'
#test("c1", ["c2"])
void c1() { };
#test("c2", ["c1"])
void c2() { };
i32 main() { return 0; };
EOF
"$CATPP" test --no-cache cyc.xpp >tcyc.out 2>tcyc.err; rc=$?
expect_rc "cyclic precondition exits 1" 1 "$rc"
expect_contains "cyclic precondition message" tcyc.err "cyclic test precondition"

cat > skipdep.xpp <<'EOF'
#test("fail")
void fail() { trap(); };
#test("after", ["fail"])
void after() { };
#test("alone")
void alone() { };
i32 main() { return 0; };
EOF
"$CATPP" test --no-cache skipdep.xpp >tsk.out 2>tsk.err; rc=$?
expect_rc "failed precondition exits 1" 1 "$rc"
expect_contains "dependent reported skipped" tsk.out "test after ... skipped (precondition failed)"
expect_contains "independent test still passed" tsk.out "test alone ... passed"
expect_contains "skip counts" tsk.out "1 passed, 1 failed, 1 skipped, 0 cached"

CACHE="$WORK/cache_lazy"
rm -rf "$CACHE"
cat > lazy.xpp <<'EOF'
i32 helper() { return 0; };
#test("lazy")
void lazy_test() { if helper() != 0 { trap(); }; };
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE" "$CATPP" test lazy.xpp >tl1.out 2>tl1.err; rc=$?
expect_rc "lazy first run exits 0" 0 "$rc"
expect_contains "lazy first run passed" tl1.out "test lazy ... passed"
CATPP_CACHE_DIR="$CACHE" "$CATPP" test lazy.xpp >tl2.out 2>tl2.err; rc=$?
expect_rc "lazy second run exits 0" 0 "$rc"
expect_contains "lazy second run cached" tl2.out "test lazy ... cached"
expect_contains "lazy cached counts" tl2.out "0 passed, 0 failed, 0 skipped, 1 cached"
CATPP_CACHE_DIR="$CACHE" "$CATPP" test --no-cache lazy.xpp >tl3.out 2>tl3.err; rc=$?
expect_rc "lazy no-cache run exits 0" 0 "$rc"
expect_contains "lazy no-cache reruns" tl3.out "test lazy ... passed"
cat > lazy.xpp <<'EOF'
i32 helper() { return 1; };
#test("lazy")
void lazy_test() { if helper() != 0 { trap(); }; };
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE" "$CATPP" test lazy.xpp >tl4.out 2>tl4.err; rc=$?
expect_rc "lazy reachable change reruns and fails" 1 "$rc"
expect_contains "lazy reachable change line" tl4.out "test lazy ... failed"

CACHE2="$WORK/cache_fail"
rm -rf "$CACHE2"
cat > failcache.xpp <<'EOF'
#test("failing")
void failing_test() { trap(); };
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE2" "$CATPP" test failcache.xpp >tfc1.out 2>tfc1.err; rc=$?
expect_rc "failing test first run exits 1" 1 "$rc"
expect_contains "failing test not cached first" tfc1.out "test failing ... failed"
CATPP_CACHE_DIR="$CACHE2" "$CATPP" test failcache.xpp >tfc2.out 2>tfc2.err; rc=$?
expect_rc "failing test second run exits 1" 1 "$rc"
expect_contains "failing test not cached second" tfc2.out "test failing ... failed"

CACHE3="$WORK/cache_pre"
rm -rf "$CACHE3"
cat > precache.xpp <<'EOF'
#test("pre")
void pre() { };
#test("post", ["pre"])
void post() { };
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE3" "$CATPP" test precache.xpp >tpc1.out 2>tpc1.err
CATPP_CACHE_DIR="$CACHE3" "$CATPP" test precache.xpp >tpc2.out 2>tpc2.err; rc=$?
expect_rc "cached precondition run exits 0" 0 "$rc"
expect_contains "cached precondition caches both" tpc2.out "0 passed, 0 failed, 0 skipped, 2 cached"

CACHE4="$WORK/cache_outside"
rm -rf "$CACHE4"
cat > outside.xpp <<'EOF'
extern("C") {
    c8* getenv(c8* name);
};
#test("env")
void env_test() { let p = getenv("CATPP_NOPE_XYZ"); };
i32 main() { return 0; };
EOF
CATPP_NOPE_XYZ=x CATPP_CACHE_DIR="$CACHE4" "$CATPP" test outside.xpp >tou1.out 2>tou1.err
CATPP_NOPE_XYZ=x CATPP_CACHE_DIR="$CACHE4" "$CATPP" test outside.xpp >tou2.out 2>tou2.err; rc=$?
expect_rc "outside C test exits 0" 0 "$rc"
expect_contains "outside C test always runs" tou2.out "test env ... passed"

cat > pure.xpp <<'EOF'
extern("C") {
    #pure
    c8* getenv(c8* name);
};
#test("env pure")
void env_pure() { let p = getenv("CATPP_NOPE_XYZ"); };
i32 main() { return 0; };
EOF
CATPP_NOPE_XYZ=x CATPP_CACHE_DIR="$CACHE4" "$CATPP" test pure.xpp >tpu1.out 2>tpu1.err
CATPP_NOPE_XYZ=x CATPP_CACHE_DIR="$CACHE4" "$CATPP" test pure.xpp >tpu2.out 2>tpu2.err; rc=$?
expect_rc "pure extern test exits 0" 0 "$rc"
expect_contains "pure extern test cached" tpu2.out "test env pure ... cached"

printf 'hello\n' > data.txt
cat > reads.xpp <<'EOF'
extern("C") {
    c8* catpp_read_file(c8* path, u64* len);
};
#test("reads")
#reads("data.txt")
void reads_test() {
    let n = 0u64;
    let p = catpp_read_file("data.txt", &n);
    if p == null { trap(); };
};
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE4" "$CATPP" test reads.xpp >tr1.out 2>tr1.err
CATPP_CACHE_DIR="$CACHE4" "$CATPP" test reads.xpp >tr2.out 2>tr2.err; rc=$?
expect_rc "reads test exits 0" 0 "$rc"
expect_contains "reads test cached" tr2.out "test reads ... cached"
printf 'changed\n' > data.txt
CATPP_CACHE_DIR="$CACHE4" "$CATPP" test reads.xpp >tr3.out 2>tr3.err
expect_contains "reads content changes key" tr3.out "test reads ... passed"

cat > reads_env.xpp <<'EOF'
extern("C") {
    c8* catpp_read_file(c8* path, u64* len);
    c8* getenv(c8* name);
};
#test("reads env")
#reads("data.txt")
void reads_env_test() {
    let n = 0u64;
    let p = catpp_read_file("data.txt", &n);
    let e = getenv("CATPP_NOPE_XYZ");
    if p == null { trap(); };
};
i32 main() { return 0; };
EOF
CATPP_CACHE_DIR="$CACHE4" "$CATPP" test reads_env.xpp >tre1.out 2>tre1.err
CATPP_CACHE_DIR="$CACHE4" "$CATPP" test reads_env.xpp >tre2.out 2>tre2.err
expect_contains "reads does not exempt other C calls" tre2.out "test reads env ... passed"

# ---------------------------------------------------------------- fmt
printf 'i32 main(){return 0;};\n' > ugly.xpp
"$CATPP" fmt ugly.xpp >f_out.out 2>f_out.err; rc=$?
expect_rc "fmt stdout exits 0" 0 "$rc"
expect_contains "fmt stdout formatted" f_out.out "    return 0;"
"$CATPP" fmt ugly.xpp -o formatted.xpp >f_write.out 2>f_write.err; rc=$?
expect_rc "fmt -o exits 0" 0 "$rc"
expect_empty "fmt -o stdout empty" f_write.out
expect_contains "fmt -o writes file" formatted.xpp "i32 main() {"
"$CATPP" fmt missing.xpp >f_miss.out 2>f_miss.err; rc=$?
expect_rc "fmt missing file exits 1" 1 "$rc"
expect_contains "fmt missing message" f_miss.err "cannot read file"
"$CATPP" fmt ugly.xpp -o no_such_dir/out.xpp >f_bad.out 2>f_bad.err; rc=$?
expect_rc "fmt bad output exits 1" 1 "$rc"
expect_contains "fmt bad output message" f_bad.err "cannot write file"
"$CATPP" fmt >f_nofile.out 2>f_nofile.err; rc=$?
expect_rc "fmt no file is usage error" 2 "$rc"
expect_contains "fmt no file message" f_nofile.err "no input file given"

# ---------------------------------------------------------------- lint
printf 'i32 main() { return 0; };\n' > clean.xpp
"$CATPP" lint clean.xpp >l_ok.out 2>l_ok.err; rc=$?
expect_rc "lint clean exits 0" 0 "$rc"
expect_empty "lint clean stdout empty" l_ok.out
expect_empty "lint clean stderr empty" l_ok.err
printf 'i32 main() { let x: i32 = ; return 0; };\n' > bad.xpp
"$CATPP" lint bad.xpp >l_bad.out 2>l_bad.err; rc=$?
expect_rc "lint syntax error exits 1" 1 "$rc"
expect_contains "lint syntax error diagnostic" l_bad.err "error[E2003]"
"$CATPP" lint missing.xpp >l_miss.out 2>l_miss.err; rc=$?
expect_rc "lint missing file exits 1" 1 "$rc"
expect_contains "lint missing message" l_miss.err "cannot read file"
"$CATPP" lint >l_nofile.out 2>l_nofile.err; rc=$?
expect_rc "lint no file is usage error" 2 "$rc"

# ---------------------------------------------------------------- doc / guide
"$CATPP" doc >d_index.out 2>d_index.err; rc=$?
expect_rc "doc index exits 0" 0 "$rc"
expect_contains "doc index has cli" d_index.out "cli"
"$CATPP" doc cli >d_cli.out 2>d_cli.err; rc=$?
expect_rc "doc cli exits 0" 0 "$rc"
expect_contains "doc cli text" d_cli.out "catpp command line"
"$CATPP" doc nope >d_bad.out 2>d_bad.err; rc=$?
expect_rc "doc unknown topic exits 2" 2 "$rc"
expect_contains "doc unknown message" d_bad.err "unknown doc topic"
"$CATPP" doc cli language >d_extra.out 2>d_extra.err; rc=$?
expect_rc "doc two topics exits 2" 2 "$rc"
"$CATPP" guide >g_index.out 2>g_index.err; rc=$?
expect_rc "guide index exits 0" 0 "$rc"
expect_contains "guide index has hello" g_index.out "hello"
"$CATPP" guide project >g_proj.out 2>g_proj.err; rc=$?
expect_rc "guide project exits 0" 0 "$rc"
expect_contains "guide project text" g_proj.out "catpp new"
"$CATPP" guide nope >g_bad.out 2>g_bad.err; rc=$?
expect_rc "guide unknown topic exits 2" 2 "$rc"
expect_contains "guide unknown message" g_bad.err "unknown guide topic"

# ---------------------------------------------------------------- bench
printf 'i32 main() { return 0; };\n' > bench_ok.xpp
"$CATPP" bench bench_ok.xpp >b_ok.out 2>b_ok.err; rc=$?
expect_rc "bench exits 0" 0 "$rc"
expect_contains "bench prints timing" b_ok.out "bench: "
"$CATPP" bench bad.xpp >b_bad.out 2>b_bad.err; rc=$?
expect_rc "bench compile error exits 1" 1 "$rc"
"$CATPP" bench missing.xpp >b_miss.out 2>b_miss.err; rc=$?
expect_rc "bench missing file exits 1" 1 "$rc"
"$CATPP" bench >b_nofile.out 2>b_nofile.err; rc=$?
expect_rc "bench no file is usage error" 2 "$rc"
"$CATPP" bench --backend c bench_ok.xpp >b_backend.out 2>b_backend.err; rc=$?
expect_rc "bench rejects --backend" 2 "$rc"
"$CATPP" test --emit ast pass.xpp >t_emit.out 2>t_emit.err; rc=$?
expect_rc "test rejects --emit" 2 "$rc"

# ---------------------------------------------------------------- repl
cat > globals.xpp <<'EOF'
i32 counter = 1;
i32 main() { return 0; };
EOF
printf 'counter = 7;\ncounter\n1 + 2\n:help\n:bogus\n:quit\n' | "$CATPP" repl globals.xpp >r_out.out 2>r_err.err; rc=$?
expect_rc "repl quit exits 0" 0 "$rc"
expect_contains "repl global assignment persists" r_out.out "7"
expect_contains "repl expression prints value" r_out.out "3"
expect_contains "repl help" r_out.out ":quit"
expect_contains "repl unknown command message" r_err.err "unknown repl command"
printf '1 + 1\n' | "$CATPP" repl >r_none.out 2>r_none.err; rc=$?
expect_rc "repl without project exits 0" 0 "$rc"
expect_contains "repl without project evaluates" r_none.out "2"
printf '1 + 1\n' | "$CATPP" repl missing.xpp >r_miss.out 2>r_miss.err; rc=$?
expect_rc "repl missing file exits 1" 1 "$rc"
expect_contains "repl missing message" r_miss.err "cannot read file"

# Amendment 010: persistent bindings, redeclare error, failed line rollback, :clear.
cat > repl_state.xpp <<'EOF'
void bump(u32& r) { r += 1; };
i32 main() { return 0; };
EOF
printf 'u32 a = 0;\nbump(a);\na\na = 9; trap();\na\nlet b = 1; trap();\nb\nlet a = 4;\n:help\n:clear\n:q\n' | "$CATPP" repl repl_state.xpp >r_state.out 2>r_state.err; rc=$?
expect_rc "repl state session exits 0" 0 "$rc"
expect_contains "repl binding persists" r_state.out "1"
expect_contains "repl failed line keeps old value" r_state.out "1"
expect_contains "repl redeclare error" r_state.err "already declared in this session"
expect_contains "repl failed declaration not added" r_state.err "unknown name"
expect_contains "repl help lists clear" r_state.out ":clear"
expect_lacks "repl clear does nothing without terminal" r_state.out "$(printf '\033')"
printf 'let z = 3;\nz\n' | "$CATPP" repl >r_eof.out 2>r_eof.err; rc=$?
expect_rc "repl binds until end of input" 0 "$rc"
expect_contains "repl binding survives to eof" r_eof.out "3"
if command -v python >/dev/null 2>&1; then
    if python -c 'import pty' >/dev/null 2>&1; then
        python - "$CATPP" "$WORK/empty" >r_tty.out 2>r_tty.err <<'PY'
import os, pty, subprocess, sys
master, slave = pty.openpty()
p = subprocess.Popen([sys.argv[1], "repl"], cwd=sys.argv[2], stdin=slave, stdout=slave, stderr=subprocess.DEVNULL)
os.close(slave)
os.write(master, b":clear\n:quit\n")
out = b""
while True:
    try:
        chunk = os.read(master, 4096)
        if not chunk:
            break
        out += chunk
    except OSError:
        break
p.wait()
os.close(master)
sys.stdout.buffer.write(out)
PY
        expect_contains "repl clear on terminal emits clear" r_tty.out "$(printf '\033[2J\033[H')"
    fi
fi

# ---------------------------------------------------------------- project resolution
mkdir -p "$WORK/proj/sub"
cat > "$WORK/proj/app.xpp" <<'EOF'
@name: "proj";
@version: "0.1.0";
@deps: [];
#test
i32 test_proj() { return 0; };
i32 main() { return 0; };
EOF
cd "$WORK/proj/sub"
"$CATPP" test >p_test.out 2>p_test.err; rc=$?
expect_rc "test finds project app.xpp" 0 "$rc"
expect_contains "test project result" p_test.out "test test_proj ... passed"
"$CATPP" fmt >p_fmt.out 2>p_fmt.err; rc=$?
expect_rc "fmt finds project app.xpp" 0 "$rc"
expect_contains "fmt project output" p_fmt.out "#test"
"$CATPP" lint >p_lint.out 2>p_lint.err; rc=$?
expect_rc "lint finds project app.xpp" 0 "$rc"

printf '\nstep 3 command tests: %d passed, %d failed\n' "$pass" "$fail"
if [ "$fail" -ne 0 ]; then exit 1; fi
exit 0

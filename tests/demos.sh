#!/usr/bin/env bash
# Demo check: compiles and runs the local demo programs with Catpp and
# compares stdout and exit code with demos/expected/.
# Usage:
#   tests/demos.sh [demo-name ...]
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CATPP="${CATPP:-$ROOT/build/catpp.exe}"
DEMOS_DIR="${DEMOS_DIR:-$ROOT/demos}"
WORK="${DEMOS_WORK:-$ROOT/build/demos}"
TIMEOUT="${DEMO_TIMEOUT:-20}"

if [ ! -x "$CATPP" ]; then
    echo "missing $CATPP; run bash build.sh first" >&2
    exit 2
fi
if [ ! -d "$DEMOS_DIR" ]; then
    echo "missing demos folder: $DEMOS_DIR" >&2
    exit 2
fi

if [ "$#" -gt 0 ]; then
    DEMOS=("$@")
else
    DEMOS=(demo demo2 demo3 demo4 demo5 demo7 demo8 demo9 demo10 demo11 demo12 demo13 demo14 demo15 demo16 demo17 demo18 demo19 demo20 demo21)
fi

run_with_timeout() {
    # $1 = timeout seconds, rest = command
    local secs="$1"; shift
    if command -v timeout >/dev/null 2>&1; then
        timeout "$secs" "$@"
    else
        "$@"
    fi
}

mkdir -p "$WORK"

pass=0
required=0
total=0

printf '%-8s %-10s %-8s %s\n' "DEMO" "CATPP" "RESULT" "NOTE"
printf '%-8s %-10s %-8s %s\n' "--------" "----------" "--------" "----"

for d in "${DEMOS[@]}"; do
    total=$((total + 1))
    src="$DEMOS_DIR/$d.xpp"
    if [ ! -f "$src" ]; then
        printf '%-8s %-10s %-8s %s\n' "$d" "-" "SKIP" "missing $src"
        continue
    fi
    required=$((required + 1))
    dir="$WORK/$d"
    rm -rf "$dir"
    mkdir -p "$dir"
    cp "$src" "$dir/$d.xpp"
    if [ -f "$DEMOS_DIR/test_include.xpp" ]; then
        cp "$DEMOS_DIR/test_include.xpp" "$dir/test_include.xpp"
    fi

    note=""
    catpp_state="fail"
    result="FAIL"

    # Compile to C with Catpp, build with gcc, run.
    catpp_rc=-1
    ( cd "$dir" && run_with_timeout "$TIMEOUT" "$CATPP" "$d.xpp" -g AetherC --emit-single -o catpp.c >catpp_compile.out 2>catpp_compile.err ) >/dev/null 2>&1
    if [ $? -eq 0 ] && [ -f "$dir/catpp.c" ] && ( cd "$dir" && gcc -std=c11 catpp.c -o catpp_prog.exe >catpp_gcc.out 2>catpp_gcc.err ); then
        ( cd "$dir" && run_with_timeout "$TIMEOUT" ./catpp_prog.exe >catpp.stdout 2>catpp.stderr ); catpp_rc=$?
        if [ "$catpp_rc" -ne 124 ] && [ "$catpp_rc" -ne 137 ]; then
            catpp_state="ok:$catpp_rc"
        else
            catpp_state="timeout"
        fi
    else
        if [ -s "$dir/catpp_compile.err" ]; then
            note="catpp: $(head -n 1 "$dir/catpp_compile.err" | tr -d '\r')"
        elif [ -s "$dir/catpp_gcc.err" ]; then
            note="catpp gcc: $(head -n 1 "$dir/catpp_gcc.err" | tr -d '\r')"
        fi
    fi

    exp_exit_file="$DEMOS_DIR/expected/$d.exit"
    exp_out_file="$DEMOS_DIR/expected/$d.stdout"
    if [ "$catpp_state" != "ok:$catpp_rc" ] || [ "$catpp_state" = "timeout" ]; then
        if [ -z "$note" ]; then note="catpp did not run"; fi
    elif [ ! -f "$exp_exit_file" ] || [ ! -f "$exp_out_file" ]; then
        note="missing expected output in $DEMOS_DIR/expected"
    else
        want_rc="$(tr -d '\r\n' < "$exp_exit_file")"
        if [ "$catpp_rc" -ne "$want_rc" ]; then
            note="exit catpp=$catpp_rc expected=$want_rc"
        elif ! cmp -s "$dir/catpp.stdout" "$exp_out_file"; then
            note="stdout differs from expected/$d.stdout"
        else
            result="PASS"
            pass=$((pass + 1))
        fi
    fi

    printf '%-8s %-10s %-8s %s\n' "$d" "$catpp_state" "$result" "$note"
done

echo
echo "demos: $pass passed, $required required, of $total"
if [ "$pass" -lt "$required" ]; then
    exit 1
fi

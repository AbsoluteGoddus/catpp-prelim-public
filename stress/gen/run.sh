#!/usr/bin/env bash
# Deterministic generated-program stress runner.
# Usage: bash stress/gen/run.sh [--count N] [--seed S] [--start N] [--jobs N] [--keep]
# Default: 2000 programs starting at seed 1. Seed log: build/.gen/seeds.log
# One-command repro for seed N: bash stress/gen/run.sh --seed N --count 1
set -u

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT" || exit 2

CATPP="./build/catpp.exe"
GEN="./build/.gen/gen.exe"
GEN_SRC="stress/gen/gen.c"
TMPROOT="build/.gen"
DRIVER="$ROOT/build/.gen_sandbox_driver.exe"
DRIVER_CPP="$ROOT/build/.gen_sandbox_driver.xpp"
DRIVER_SRC="stress/sandbox_driver.xpp"
COUNT=2000
START=1
SEED_ONLY=""
JOBS=$(nproc 2>/dev/null || echo 8)
KEEP=0
while [ $# -gt 0 ]; do
    case "$1" in
        --count) COUNT="$2"; shift 2;;
        --start) START="$2"; shift 2;;
        --seed) START="$2"; SEED_ONLY="$2"; shift 2;;
        --jobs) JOBS="$2"; shift 2;;
        --keep) KEEP=1; shift;;
        *) echo "gen: unknown arg $1" >&2; exit 2;;
    esac
done
if [ -n "$SEED_ONLY" ]; then COUNT=1; fi

if [ ! -x "$CATPP" ]; then echo "gen: build/catpp.exe missing; run bash build.sh" >&2; exit 2; fi

mkdir -p "$TMPROOT"
if [ ! -x "$GEN" ] || [ "$GEN_SRC" -nt "$GEN" ]; then
    gcc -O2 -o "$GEN" "$GEN_SRC" || { echo "gen: failed to build generator" >&2; exit 2; }
fi
if [ ! -x "$DRIVER" ] || [ "$DRIVER_SRC" -nt "$DRIVER" ]; then
    cp "$DRIVER_SRC" "$DRIVER_CPP"
    "$CATPP" run --backend c "$DRIVER_CPP" -- /none /none >"$TMPROOT/driver_build.log" 2>&1 || true
    if [ ! -x "$DRIVER" ]; then
        echo "gen: failed to build sandbox driver" >&2
        cat "$TMPROOT/driver_build.log" >&2
        exit 2
    fi
fi

# Per-seed runner used by parallel workers.
run_seed() {
    local seed="$1"
    local dir="$TMPROOT/case_$seed"
    mkdir -p "$dir"
    local src="$dir/case_$seed.xpp"
    "$GEN" "$seed" "$dir" > "$src" || return 1
    local t0=$(date +%s%3N 2>/dev/null || echo 0)

    local iout="$dir/i.out" ierr="$dir/i.err"
    local cout="$dir/c.out" cerr="$dir/c.err"
    local irc crc
    (
        ulimit -v 2097152 2>/dev/null || true
        timeout 30 "$CATPP" run --interp "$src" >"$iout" 2>"$ierr"
    )
    irc=$?
    (
        ulimit -v 2097152 2>/dev/null || true
        timeout 30 "$CATPP" run --backend c "$src" >"$cout" 2>"$cerr"
    )
    crc=$?
    local t1=$(date +%s%3N 2>/dev/null || echo 0)
    local elapsed=$((t1 - t0))

    rm -f "$dir/case_$seed.c" "$dir/case_$seed.exe" "$dir/case_$seed.tokens.txt" "$dir/case_$seed.ast.txt" "$dir/sandbox_allowed.txt"
    tr -d '\r' <"$iout" >"$dir/i.out.n"
    tr -d '\r' <"$ierr" >"$dir/i.err.n"
    tr -d '\r' <"$cout" >"$dir/c.out.n"
    tr -d '\r' <"$cerr" >"$dir/c.err.n"
    local expect="GEN_OK_$seed"
    local reason=""
    if [ "$elapsed" -gt 30000 ]; then reason="$reason time>30s"; fi
    if [ "$irc" = "124" ] || [ "$crc" = "124" ]; then reason="$reason timeout"; fi
    if [ "$irc" != "0" ]; then reason="$reason interp-exit=$irc"; fi
    if [ "$crc" != "0" ]; then reason="$reason codegen-exit=$crc"; fi
    if ! grep -Fxq "$expect" "$dir/i.out.n"; then reason="$reason interp-no-known-line"; fi
    if ! grep -Fxq "$expect" "$dir/c.out.n"; then reason="$reason codegen-no-known-line"; fi
    if ! cmp -s "$dir/i.out.n" "$dir/c.out.n"; then reason="$reason stdout-diff"; fi
    if grep -Eqi "panic|Segmentation fault|Aborted|signal|stack overflow|internal compiler error|E9999" "$dir/i.err.n" "$dir/c.err.n"; then
        reason="$reason crash-or-panic"
    fi
    if grep -q 'features=.*sandbox_env' "$src"; then
        local aout="$dir/a.out" aerr="$dir/a.err" arc=0
        (
            ulimit -v 2097152 2>/dev/null || true
            timeout 30 "$DRIVER" "$dir/allowed_$seed.xpp" "$dir/sandbox_$seed.conf" >"$aout" 2>"$aerr"
        )
        arc=$?
        tr -d '\r' <"$aout" >"$dir/a.out.n"
        if [ "$arc" != "0" ]; then reason="$reason allowed-exit=$arc"; fi
        if ! grep -Fxq "$expect" "$dir/a.out.n"; then reason="$reason allowed-no-known-line"; fi
        local bout="$dir/b.out" berr="$dir/b.err" brc=0
        (
            ulimit -v 2097152 2>/dev/null || true
            timeout 30 "$DRIVER" "$dir/blocked_$seed.xpp" "$dir/sandbox_$seed.conf" >"$bout" 2>"$berr"
        )
        brc=$?
        tr -d '\r' <"$berr" >"$dir/b.err.n"
        if [ "$brc" != "1" ]; then reason="$reason blocked-exit=$brc"; fi
        if ! grep -q "R1022" "$dir/b.err.n"; then reason="$reason blocked-no-R1022"; fi
    fi
    if [ -n "$reason" ]; then
        echo "FAIL seed=$seed:$reason repro=bash stress/gen/run.sh --seed $seed --count 1"
        return 1
    fi
    if [ "$KEEP" = "0" ]; then
        rm -rf "$dir"
    fi
    echo "PASS seed=$seed"
    return 0
}
export -f run_seed
export ROOT TMPROOT CATPP GEN KEEP DRIVER
cd "$ROOT" || exit 2

rm -f "$TMPROOT/seeds.log" "$TMPROOT/run.log"
for ((s = START; s < START + COUNT; s++)); do
    echo "$s $TMPROOT/case_$s/case_$s.xpp" >> "$TMPROOT/seeds.log"
done

# Run jobs in parallel by feeding seeds to xargs.
seq "$START" $((START + COUNT - 1)) | xargs -P "$JOBS" -I{} bash -c 'run_seed "$@"' _ {} > "$TMPROOT/run.log" 2>&1
total="$COUNT"
pass=$(grep -c "^PASS " "$TMPROOT/run.log" || true)
fail=$(grep -c "^FAIL " "$TMPROOT/run.log" || true)
echo "gen: total=$total pass=$pass fail=$fail"
if [ "$fail" -ne 0 ]; then
    grep "^FAIL " "$TMPROOT/run.log" | head -40
    exit 1
fi
exit 0

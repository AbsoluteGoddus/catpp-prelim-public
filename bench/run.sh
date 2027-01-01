#!/usr/bin/env bash
# Times Catpp compiler stages and compiled/interpreter benchmark programs.
# Run from the repository root: bash bench/run.sh [catpp-binary]
set -e
cd "$(dirname "$0")/.."

CATPP="${1:-./build/catpp.exe}"
OUT="build/bench"
mkdir -p "$OUT"
now_ms() { date +%s%3N; }

best_run_ms() {
    local best=999999999
    for i in 1 2 3; do
        local s e d ec
        s="$(now_ms)"
        if "$@" >/dev/null 2>&1; then ec=0; else ec=$?; fi
        e="$(now_ms)"
        d=$((e - s))
        if [ "$d" -lt "$best" ]; then best="$d"; fi
    done
    BEST_MS="$best"
    LAST_EC="$ec"
}

echo "catpp=$CATPP"
echo "== compiler stages =="

t="$(now_ms)"
"$CATPP" check --emit c -o "$OUT/catpp_self.c" code/v0/main.xpp
SELF_C_MS=$(( $(now_ms) - t ))

t="$(now_ms)"
gcc -std=c11 "$OUT/catpp_self.c" -o "$OUT/catpp_self.exe"
SELF_GCC_MS=$(( $(now_ms) - t ))

t="$(now_ms)"
"$CATPP" check --emit c -o "$OUT/tester.c" tests/tester.xpp
TESTER_C_MS=$(( $(now_ms) - t ))

t="$(now_ms)"
gcc -std=c11 "$OUT/tester.c" -o "$OUT/tester_bench.exe"
TESTER_GCC_MS=$(( $(now_ms) - t ))

t="$(now_ms)"
"$CATPP" check --emit c -o "$OUT/empty.c" bench/empty.xpp
EMPTY_C_MS=$(( $(now_ms) - t ))

t="$(now_ms)"
"$CATPP" check --emit c -o "$OUT/comptime.c" bench/comptime.xpp
COMPTIME_C_MS=$(( $(now_ms) - t ))

best_run_ms "$CATPP" run --interp bench/empty.xpp
INTERP_EMPTY_MS="$BEST_MS"

best_run_ms "$CATPP" run --interp bench/interp.xpp
INTERP_MS="$BEST_MS"

echo "compile_self_c_ms=$SELF_C_MS"
echo "compile_self_gcc_ms=$SELF_GCC_MS"
echo "compile_tester_c_ms=$TESTER_C_MS"
echo "compile_tester_gcc_ms=$TESTER_GCC_MS"
echo "compile_empty_c_ms=$EMPTY_C_MS"
echo "compile_comptime_c_ms=$COMPTIME_C_MS"
echo "interp_empty_ms=$INTERP_EMPTY_MS"
echo "interp_bench_ms=$INTERP_MS"

echo "== compiler scaling =="
for n in 250 1000 4000; do
    SRC="$OUT/scale_$n.xpp"
    : > "$SRC"
    for i in $(seq 1 "$n"); do
        printf 'i32 f%s(i32 x) { return x + %s; };\n' "$i" "$i" >> "$SRC"
    done
    printf 'i32 main() { return f1(1) %% 251; };\n' >> "$SRC"
    t="$(now_ms)"
    "$CATPP" check --emit c -o "$OUT/scale_$n.c" "$SRC"
    SCALE_MS=$(( $(now_ms) - t ))
    echo "scale_funcs=$n compile_c_ms=$SCALE_MS"
done

echo "== programs =="
for name in arith fib structs memory strings comptime interp; do
    SRC="bench/$name.xpp"
    C="$OUT/$name.c"
    EXE="$OUT/${name}_bench.exe"
    t="$(now_ms)"
    "$CATPP" check --emit c -o "$C" "$SRC"
    C_MS=$(( $(now_ms) - t ))
    t="$(now_ms)"
    gcc -std=c11 "$C" -o "$EXE"
    G_MS=$(( $(now_ms) - t ))
    best_run_ms "$EXE"
    echo "bench=$name compile_c_ms=$C_MS gcc_ms=$G_MS run_ms_best3=$BEST_MS exit=$LAST_EC"
done

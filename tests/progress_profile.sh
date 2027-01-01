#!/usr/bin/env bash
# Checks --progress, --progress=json, --profile and --profile=json shape on a
# small build and on the interpreter. All report text goes to stderr only.
set -e
cd "$(dirname "$0")/.."

CATPP=./build/catpp.exe
if [ ! -f "$CATPP" ]; then
    echo "progress_profile: missing $CATPP" >&2
    exit 1
fi

WORK=build/.progress_profile_test
CACHE="$WORK/cache"
EXE="$WORK/small.exe"
SRC="$WORK/small.xpp"
rm -rf "$WORK"
mkdir -p "$WORK"
printf 'pub i32 main() { return 0; };\n' > "$SRC"

fail() {
    echo "progress_profile: $1" >&2
    exit 1
}

run_build() {
    local flag="$1"
    local err="$WORK/err.txt"
    local out="$WORK/out.txt"
    CATPP_CACHE_DIR="$CACHE" "$CATPP" build --use-c "$flag" -o "$EXE" "$SRC" >"$out" 2>"$err"
    if [ -s "$out" ]; then fail "$flag wrote to stdout"; fi
}

has_step() {
    local file="$1"
    local step="$2"
    grep -q "progress: $step " "$file" || fail "missing plain step $step"
}

has_json_step() {
    local file="$1"
    local step="$2"
    grep -q "^$(printf '{"step":"%s","name":"' "$step")" "$file" || fail "missing JSON step $step"
}

# Cold split build: progress includes the per-file and build steps.
run_build --progress
has_step "$WORK/err.txt" load
has_step "$WORK/err.txt" cache
has_step "$WORK/err.txt" hash
for step in lex parse analyze comptime prove emit gcc link; do
    has_step "$WORK/err.txt" "$step"
done
has_step "$WORK/err.txt" "cache miss"

# Warm build: cache hit is reported.
run_build --progress
has_step "$WORK/err.txt" "cache hit"

# JSON Lines form, one object per line with step and name.
rm -rf "$CACHE"
run_build --progress=json
if grep -v '^{"step":"[^"]*","name":".*"}$' "$WORK/err.txt" >/dev/null; then
    fail "--progress=json printed a non-JSON line"
fi
for step in load "cache check" "cache miss" lex parse analyze emit; do
    has_json_step "$WORK/err.txt" "$step"
done

# Human profile table: a row per part, total, slowest files, critical path.
run_build --profile
for marker in '^profile:' '^part	wall_ms	calls	count$' '^load	' '^hash	' \
    '^cache check	' '^cache hit	' '^cache miss	' '^lex	' '^parse	' \
    '^analyze	' '^comptime	' '^prove	' '^emit	' '^gcc	' '^link	' \
    '^total	' '^slowest files:$' '^critical path: '; do
    grep -Eq "$marker" "$WORK/err.txt" || fail "missing profile line $marker"
done

# JSON profile form has the same table data.
run_build --profile=json
P="$WORK/err.txt"
for key in '"profile":[' '"part":"load"' '"part":"cache hit"' '"part":"emit"' \
    '"wall_ms":' '"calls":' '"count":' '"total_ms":' \
    '"slowest_files":[' '"critical_path":['; do
    grep -Fq "$key" "$P" || fail "missing profile JSON key $key"
done
if [ "$(wc -l < "$P" | tr -d ' ')" -ne 1 ]; then
    fail "--profile=json did not print one JSON object"
fi

# Interpreter path uses the same trace output and stays on stderr.
OUT="$WORK/interp_out.txt"
ERR="$WORK/interp_err.txt"
"$CATPP" run --interp --no-cache --progress --profile=json "$SRC" >"$OUT" 2>"$ERR"
if [ -s "$OUT" ]; then fail "interpreter wrote to stdout"; fi
has_step "$ERR" load
has_step "$ERR" lex
has_step "$ERR" parse
has_step "$ERR" analyze
grep -Fq '{"profile":[' "$ERR" || fail "interpreter missing profile JSON"

# Legacy CATPP_BUILD_TIMING still prints its old two-line timing format.
ERR="$WORK/legacy_err.txt"
CATPP_CACHE_DIR="$CACHE" CATPP_BUILD_TIMING=1 "$CATPP" build --use-c -o "$EXE" "$SRC" >/dev/null 2>"$ERR"
grep -q '^catpp_timing_ms: catpp=' "$ERR" || fail "legacy timing line missing"
grep -q '^catpp_breakdown_ms: load=' "$ERR" || fail "legacy breakdown line missing"

echo "PASS progress_profile: progress/json/profile/profile-json/interp/legacy"

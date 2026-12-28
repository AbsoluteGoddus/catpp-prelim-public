#!/usr/bin/env bash
# Builds catpp v0 and the test runner using Catpp only.
# Uses build/catpp.exe as the cached compiler when the source changed.
# --full rebuilds Catpp by Catpp from the store binary.
# Run from the repository root: ./build.sh [--full]
set -e
cd "$(dirname "$0")"

STORE="${CATPP_BINARIES:-$(cd .. && pwd)/catpp_binaries}"

FULL=0
for arg in "$@"; do
    case "$arg" in
        --full) FULL=1 ;;
        *) echo "build.sh: unknown option: $arg" >&2; exit 2 ;;
    esac
done

mkdir -p build

# Milliseconds from bash's builtin microsecond clock (no process spawn).
now_ms() {
    if [ -n "${EPOCHREALTIME-}" ]; then
        local t="${EPOCHREALTIME/./}"
        printf '%s\n' "$((10#${t:0:${#t}-3}))"
    else
        date +%s%3N
    fi
}
T0="$(now_ms)"
CATPP_MS=0
GCC_MS=0
LINK_MS=0

# All source files in deterministic glob order, plus the test runner source.
# One sha256sum call covers everything; the last line is the test runner.
shopt -s globstar nullglob
SRC_FILES=(code/**/*.xpp include/**/*.xpp include/**/*.h)
HASHES="$(sha256sum "${SRC_FILES[@]}" tests/tester.xpp)"
TESTER_LINE="${HASHES##*$'\n'}"
SRC_SIG="${HASHES%$'\n'*}"
TESTER_SIG="$SRC_SIG:${TESTER_LINE%% *}"

ensure_store_binary() {
    if [ ! -f "$STORE/catpp.exe" ]; then
        echo "build.sh: missing Catpp store binary: $STORE/catpp.exe" >&2
        echo "build.sh: set CATPP_BINARIES to the folder with catpp.exe" >&2
        exit 2
    fi
}

if [ "$FULL" = "1" ]; then
    ensure_store_binary
    cp "$STORE/catpp.exe" build/catpp.exe
    echo "build.sh: rebuilding Catpp by Catpp from $STORE/catpp.exe"
    OLD_CATPP_SIG=""
    OLD_TESTER_SIG=""
elif [ ! -f build/catpp.exe ]; then
    ensure_store_binary
    cp "$STORE/catpp.exe" build/catpp.exe
    echo "build.sh: bootstrapped build/catpp.exe from $STORE/catpp.exe"
    OLD_CATPP_SIG=""
    OLD_TESTER_SIG=""
else
    OLD_CATPP_SIG="$(cat build/catpp.sig 2>/dev/null || true)"
    OLD_TESTER_SIG="$(cat build/tester.sig 2>/dev/null || true)"
fi

NEED_CATPP=0
if [ "$FULL" = "1" ] || [ "$OLD_CATPP_SIG" != "$SRC_SIG" ]; then
    NEED_CATPP=1
fi

NEED_TESTER=0
if [ "$FULL" = "1" ] || [ "$NEED_CATPP" = "1" ]; then
    NEED_TESTER=1
elif [ ! -f build/tester.exe ] || [ "$OLD_TESTER_SIG" != "$TESTER_SIG" ]; then
    NEED_TESTER=1
fi

if [ "$NEED_CATPP" = "0" ] && [ "$NEED_TESTER" = "0" ]; then
    echo "build.sh: source unchanged, keeping build/catpp.exe and build/tester.exe"
    exit 0
fi

# Runs the default split build (per-module objects + cached link) and adds the
# compiler's measured catpp/gcc/link times to the totals.
run_split_build() {
    local tool="$1"
    local src="$2"
    local exe="$3"
    local extra="${4:-}"
    local ef="build/.catpp_build.err"
    local rc line cms gms lms
    set +e
    if [ -n "$extra" ]; then
        CATPP_BUILD_TIMING=1 "$tool" "$src" -g AetherC --build --opt -o "$exe" 2>"$ef"
    else
        CATPP_BUILD_TIMING=1 "$tool" "$src" -g AetherC --build -o "$exe" 2>"$ef"
    fi
    rc=$?
    set -e
    if [ "$rc" -ne 0 ]; then
        cat "$ef" >&2
        exit "$rc"
    fi
    line="$(grep '^catpp_timing_ms:' "$ef" | tail -n 1 || true)"
    if [ -n "$line" ]; then
        cms="$(printf '%s\n' "$line" | sed -n 's/.*catpp=\([0-9]*\).*/\1/p')"
        gms="$(printf '%s\n' "$line" | sed -n 's/.*gcc=\([0-9]*\).*/\1/p')"
        lms="$(printf '%s\n' "$line" | sed -n 's/.*link=\([0-9]*\).*/\1/p')"
        CATPP_MS=$((CATPP_MS + ${cms:-0}))
        GCC_MS=$((GCC_MS + ${gms:-0}))
        LINK_MS=$((LINK_MS + ${lms:-0}))
    fi
    rm -f "$ef"
}

if [ "$NEED_CATPP" = "1" ]; then
    cp -f build/catpp.exe build/catpp_tool.exe
    run_split_build ./build/catpp_tool.exe code/v0/main.xpp build/catpp.exe --opt
    rm -f build/catpp_tool.exe
    NEED_TESTER=1
fi

if [ "$NEED_TESTER" = "1" ]; then
    run_split_build ./build/catpp.exe tests/tester.xpp build/tester.exe
fi

printf '%s\n' "$SRC_SIG" > build/catpp.sig
printf '%s\n' "$TESTER_SIG" > build/tester.sig
TOTAL_MS=$(( $(now_ms) - T0 ))
echo "built build/catpp.exe and build/tester.exe"
echo "timing_ms: catpp=${CATPP_MS} gcc=${GCC_MS} link=${LINK_MS} total=${TOTAL_MS}"

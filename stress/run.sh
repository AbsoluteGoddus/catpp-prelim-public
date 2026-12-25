#!/usr/bin/env bash
# Adversarial stress-test runner for Cat++.
# Usage: bash stress/run.sh [case-name-filter]
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

CATPP="./build/catpp.exe"
if [ ! -x "$CATPP" ]; then
    echo "stress: build/catpp.exe is missing; run bash build.sh first" >&2
    exit 2
fi

FILTER="${1:-}"
TIMEOUT="${STRESS_TIMEOUT:-30}"
TMPROOT="$ROOT/build/.stress_tmp"
DRIVER_X="$ROOT/build/.stress_driver.exe"
DRIVER_CPP="$ROOT/build/.stress_driver.xpp"
DRIVER_SRC="$ROOT/stress/sandbox_driver.xpp"

rm -rf "$TMPROOT"
mkdir -p "$TMPROOT"

# Build the restricted-environment driver once and cache it under build/.
if [ ! -x "$DRIVER_X" ] || [ "$DRIVER_SRC" -nt "$DRIVER_X" ]; then
    cp "$DRIVER_SRC" "$DRIVER_CPP"
    "$CATPP" "$DRIVER_CPP" -g AetherC --run -- /none /none >"$TMPROOT/driver_build.log" 2>&1
    if [ ! -x "$DRIVER_X" ]; then
        echo "stress: could not build sandbox driver" >&2
        cat "$TMPROOT/driver_build.log" >&2
        exit 2
    fi
fi

total=0
passed=0
opens=0
failed=0
timeouts=0

for CASE in stress/cases/*; do
    [ -d "$CASE" ] || continue
    name="$(basename "$CASE")"
    if [ -n "$FILTER" ] && [[ "$name" != *"$FILTER"* ]]; then
        continue
    fi
    src="$CASE/$name.xpp"
    if [ ! -f "$src" ]; then
        echo "FAIL  $name: missing $src"
        failed=$((failed + 1))
        total=$((total + 1))
        continue
    fi
    total=$((total + 1))
    ctmp="$TMPROOT/$name"
    mkdir -p "$ctmp"
    out="$ctmp/stdout"
    err="$ctmp/stderr"
    rc=0

    case_timeout="$TIMEOUT"
    if [ -f "$CASE/timeout.txt" ]; then
        case_timeout="$(tr -d '
' <"$CASE/timeout.txt")"
    fi
    if [ -f "$CASE/sandbox.conf" ]; then
        timeout "$case_timeout" "$DRIVER_X" "$src" "$CASE/sandbox.conf" >"$out" 2>"$err"
        rc=$?
    else
        cmdline="--interp"
        if [ -f "$CASE/cmd" ]; then
            cmdline="$(head -n 1 "$CASE/cmd")"
        fi
        cmdline="${cmdline//@TMP@/$ctmp}"
        read -r -a ARGS <<< "$cmdline"
        timeout "$case_timeout" "$CATPP" "$src" "${ARGS[@]}" >"$out" 2>"$err"
        rc=$?
        # Clean generated C/exe files next to the case source.
        rm -f "$CASE/$name.c" "$CASE/$name.exe"
    fi

    if [ "$rc" -eq 124 ]; then
        if [ -f "$CASE/open.txt" ]; then
            echo "OPEN  $name: TIMEOUT after ${case_timeout}s ($(head -n 1 "$CASE/open.txt"))"
            opens=$((opens + 1))
            timeouts=$((timeouts + 1))
            continue
        fi
        echo "FAIL  $name: TIMEOUT after ${case_timeout}s"
        failed=$((failed + 1))
        timeouts=$((timeouts + 1))
        continue
    fi

    tr -d '\r' <"$out" >"$ctmp/stdout.norm"
    tr -d '\r' <"$err" >"$ctmp/stderr.norm"
    cat "$ctmp/stdout.norm" "$ctmp/stderr.norm" >"$ctmp/combined.norm"

    exp_exit="0"
    if [ -f "$CASE/expected/exit.txt" ]; then
        exp_exit="$(tr -d '\r\n' <"$CASE/expected/exit.txt")"
    fi
    if [ -f "$CASE/expected/stdout.txt" ]; then
        tr -d '\r' <"$CASE/expected/stdout.txt" >"$ctmp/exp_stdout.norm"
    else
        : >"$ctmp/exp_stdout.norm"
    fi

    reason=""
    if [ "$rc" != "$exp_exit" ]; then
        reason="$reason exit=$rc(want $exp_exit)"
    fi
    if ! cmp -s "$ctmp/stdout.norm" "$ctmp/exp_stdout.norm"; then
        reason="$reason stdout-diff"
    fi
    if [ -f "$CASE/expected/stderr.txt" ]; then
        tr -d '\r' <"$CASE/expected/stderr.txt" >"$ctmp/exp_stderr.norm"
        if ! cmp -s "$ctmp/stderr.norm" "$ctmp/exp_stderr.norm"; then
            reason="$reason stderr-diff"
        fi
    fi
    if [ -f "$CASE/expected/contains.txt" ]; then
        while IFS= read -r needle || [ -n "$needle" ]; do
            needle="${needle%$'\r'}"
            [ -z "$needle" ] && continue
            if ! grep -Fq -- "$needle" "$ctmp/combined.norm"; then
                reason="$reason missing[$needle]"
            fi
        done <"$CASE/expected/contains.txt"
    fi

    if [ -f "$CASE/open.txt" ]; then
        if [ -z "$reason" ]; then
            echo "XPASS $name: listed open but now matches expected ($(head -n 1 "$CASE/open.txt"))"
            failed=$((failed + 1))
        else
            echo "OPEN  $name:$reason"
            opens=$((opens + 1))
        fi
    else
        if [ -z "$reason" ]; then
            echo "PASS  $name"
            passed=$((passed + 1))
        else
            echo "FAIL  $name:$reason"
            failed=$((failed + 1))
        fi
    fi
done

echo "stress: total=$total pass=$passed open=$opens fail=$failed timeout=$timeouts"
if [ "$failed" -ne 0 ]; then
    exit 1
fi
exit 0

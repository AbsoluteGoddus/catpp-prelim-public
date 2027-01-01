#!/usr/bin/env bash
# Builds and runs the example projects with both backends.
# Checks exit code and output, compares agent diagnostics, and checks that
# negative example files fail to compile with their expected error code.
set -u
cd "$(dirname "$0")/.." || exit 2
if [ ! -x build/catpp.exe ]; then
    bash build.sh || exit 2
fi
CATPP=./build/catpp.exe
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
pass=0
fail=0

norm() { tr -d '\r' < "$1"; }

for name in proven_result_access tuple_basic demote_profile cleanup_on_try composite_bounds generic_bounds type_invariants; do
    ok=1
    flags=""
    if [ -f "examples/$name/run_flags.txt" ]; then
        flags="$(tr -d '\r\n' < "examples/$name/run_flags.txt")"
    fi
    # Plain runs: check exit code and output.
    $CATPP run --backend c $flags "examples/$name/main.xpp" > "$TMP/c.out" 2> "$TMP/c.err"
    crc=$?
    $CATPP run --interp $flags "examples/$name/main.xpp" > "$TMP/i.out" 2> "$TMP/i.err"
    irc=$?
    norm "$TMP/c.out" > "$TMP/c.out.n"
    norm "$TMP/i.out" > "$TMP/i.out.n"
    if [ "$crc" -ne 0 ] || [ "$irc" -ne 0 ]; then
        echo "FAIL $name: exit code aetherc=$crc interp=$irc"
        ok=0
    fi
    if [ "$(cat "$TMP/c.out.n")" != "$name: ok" ]; then
        echo "FAIL $name: aetherc output is not \`$name: ok\`"
        head -3 "$TMP/c.err" | sed 's/^/  /'
        ok=0
    fi
    if ! cmp -s "$TMP/c.out.n" "$TMP/i.out.n"; then
        echo "FAIL $name: aetherc and interp output differ"
        ok=0
    fi
    # Agent runs: compare diagnostics on stderr between both backends.
    $CATPP run --backend c $flags --format agent "examples/$name/main.xpp" > "$TMP/ca.out" 2> "$TMP/ca.err"
    carc=$?
    $CATPP run --interp $flags --format agent "examples/$name/main.xpp" > "$TMP/ia.out" 2> "$TMP/ia.err"
    iarc=$?
    norm "$TMP/ca.err" > "$TMP/ca.err.n"
    norm "$TMP/ia.err" > "$TMP/ia.err.n"
    if [ "$carc" -ne 0 ] || [ "$iarc" -ne 0 ]; then
        echo "FAIL $name: agent run exit code aetherc=$carc interp=$iarc"
        ok=0
    fi
    if ! cmp -s "$TMP/ca.err.n" "$TMP/ia.err.n"; then
        echo "FAIL $name: agent diagnostics differ"
        diff -u "$TMP/ca.err.n" "$TMP/ia.err.n" | head -8 | sed 's/^/  /'
        ok=0
    fi
    if [ "$ok" -eq 1 ]; then
        echo "PASS $name"
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
    fi
    # Negative files: every other .xpp file in the project must fail to compile.
    for neg in examples/$name/*.xpp; do
        [ -f "$neg" ] || continue
        [ "$neg" = "examples/$name/main.xpp" ] && continue
        base="${neg%.xpp}"
        code="E2006"
        if [ -f "$base.code" ]; then code="$(tr -d '\r\n' < "$base.code")"; fi
        nok=1
        $CATPP check --emit c --format agent "$neg" > "$TMP/nc.out" 2> "$TMP/nc.err"
        nrc=$?
        $CATPP run --interp --format agent "$neg" > "$TMP/ni.out" 2> "$TMP/ni.err"
        nirc=$?
        norm "$TMP/nc.err" > "$TMP/nc.err.n"
        norm "$TMP/ni.err" > "$TMP/ni.err.n"
        if [ "$nrc" -eq 0 ] || [ "$nirc" -eq 0 ]; then
            echo "FAIL $base: expected compile failure (aetherc=$nrc interp=$nirc)"
            nok=0
        fi
        if ! grep -Fq "\"$code\"" "$TMP/nc.err.n" || ! grep -Fq "\"$code\"" "$TMP/ni.err.n"; then
            echo "FAIL $base: expected diagnostic code $code"
            head -2 "$TMP/nc.err.n" | sed 's/^/  /'
            head -2 "$TMP/ni.err.n" | sed 's/^/  /'
            nok=0
        fi
        if ! cmp -s "$TMP/nc.err.n" "$TMP/ni.err.n"; then
            echo "FAIL $base: negative-case agent diagnostics differ"
            nok=0
        fi
        if [ "$nok" -eq 1 ]; then
            echo "PASS $base (compile failure $code)"
            pass=$((pass + 1))
        else
            fail=$((fail + 1))
        fi
    done
done

echo "run_examples: $pass passed, $fail failed"
if [ "$fail" -ne 0 ]; then exit 1; fi
exit 0

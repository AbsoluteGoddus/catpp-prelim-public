#!/usr/bin/env bash
# Checks that external @c_include header bytes are part of the object key.
# It changes include/csupport.h, rebuilds the compiler, and checks that every
# split module (the modules whose C includes csupport.h) is rebuilt, while a
# restored header reuses the old cached objects and a warm build runs no gcc.
set -e
cd "$(dirname "$0")/.."

CATPP=./build/catpp.exe
if [ ! -f "$CATPP" ]; then
    echo "cache_ext_include: missing $CATPP" >&2
    exit 1
fi

CACHE=build/.ext_include_cache
EXE=build/.ext_include_test.exe
LOG=build/.ext_include.log
MARK=build/.ext_include.marker
BAK=build/.csupport.h.bak
rm -rf "$CACHE" "$EXE" "$EXE.catpp_build" "$LOG" "$MARK"
cp include/csupport.h "$BAK"
restore() {
    cp "$BAK" include/csupport.h
    rm -f "$BAK" "$MARK" "$LOG"
}
trap restore EXIT

run_build() {
    CATPP_CACHE_DIR="$CACHE" CATPP_BUILD_TIMING=1 "$CATPP" code/v0/main.xpp -g AetherC --build -o "$EXE" >/dev/null 2>"$LOG"
    LINE="$(grep '^catpp_timing_ms:' "$LOG" | tail -n 1)"
    gcc="$(printf '%s\n' "$LINE" | sed -n 's/.* gcc=\([0-9]*\).*/\1/p')"
    link="$(printf '%s\n' "$LINE" | sed -n 's/.* link=\([0-9]*\).*/\1/p')"
    modules="$(printf '%s\n' "$LINE" | sed -n 's/.* modules=\([0-9]*\).*/\1/p')"
}

run_build
if [ "${gcc:-0}" -le 0 ]; then echo "cache_ext_include: cold build ran no gcc" >&2; exit 1; fi
if [ "${modules:-0}" -le 0 ]; then echo "cache_ext_include: missing module count" >&2; exit 1; fi

run_build
if [ "${gcc:-1}" -ne 0 ] || [ "${link:-1}" -ne 0 ]; then
    echo "cache_ext_include: warm build was not a no-op (gcc=$gcc link=$link)" >&2
    exit 1
fi

printf '\n/* cache_ext_include probe */\n' >> include/csupport.h
touch "$MARK"
run_build
if [ "${gcc:-0}" -le 0 ]; then echo "cache_ext_include: csupport.h change ran no gcc" >&2; exit 1; fi
rebuilt="$(find "$CACHE/obj" -name '*.meta' -newer "$MARK" | wc -l | tr -d ' ')"
if [ "$rebuilt" -ne "$modules" ]; then
    echo "cache_ext_include: rebuilt $rebuilt modules, expected $modules" >&2
    exit 1
fi

cp "$BAK" include/csupport.h
run_build
if [ "${gcc:-1}" -ne 0 ]; then
    echo "cache_ext_include: restored csupport.h ran gcc ($gcc)" >&2
    exit 1
fi
run_build
if [ "${gcc:-1}" -ne 0 ] || [ "${link:-1}" -ne 0 ]; then
    echo "cache_ext_include: restored warm build was not a no-op" >&2
    exit 1
fi

echo "PASS cache_ext_include: modules=$modules rebuilt_after_csupport_change=$rebuilt"

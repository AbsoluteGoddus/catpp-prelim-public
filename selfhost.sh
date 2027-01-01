#!/usr/bin/env bash
# Self-host check for Catpp v0 (M6).
# 1. build.sh keeps build/catpp.exe current (bootstrap once from the store if
#    build/catpp.exe is missing).
# 2. Stage 1 compiles Catpp's own source to C (check --emit c); gcc builds stage 2.
# 3. Stage 2 runs the whole test suite.
# 4. Stage 2 compiles Catpp again; stage 3 C must equal stage 2 C.
set -e
cd "$(dirname "$0")"
bash build.sh
mkdir -p build/self
./build/catpp.exe check --emit c --single -o build/self/s2.c code/v0/main.xpp
STACK_FLAG=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) STACK_FLAG="-Wl,--stack,8388608" ;;
esac
gcc -std=c11 $STACK_FLAG build/self/s2.c -o build/self/catpp_s2.exe
./build/tester.exe ./build/self/catpp_s2.exe tests
./build/self/catpp_s2.exe check --emit c --single -o build/self/s3.c code/v0/main.xpp
if diff -q build/self/s2.c build/self/s3.c >/dev/null; then
    echo "selfhost: stage2 and stage3 C are identical"
else
    echo "selfhost: stage2 and stage3 C differ" >&2
    exit 1
fi
find tests -maxdepth 2 -type f \( -name '*.c' -o -name '*.exe' -o -name '*.tokens.txt' -o -name '*.ast.txt' -o -name '*.dumps.txt' \) -delete
rm -rf tests/.tester_tmp

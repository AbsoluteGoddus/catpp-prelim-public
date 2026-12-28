#!/usr/bin/env bash
# Builds the X++ analysis engine and formatter with the cached Catpp binary.
# Run from anywhere: bash analysis/build.sh
# Output: build/xpp-analysis.exe
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

if [ ! -f build/catpp.exe ]; then
    echo "analysis/build.sh: missing build/catpp.exe; run ./build.sh first" >&2
    exit 2
fi

mkdir -p build/analysis
./build/catpp.exe analysis/src/main.xpp -g AetherC -o build/analysis/main.c
gcc -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe \
    build/analysis/main.c analysis/support.c -o build/xpp-analysis.exe
echo "built build/xpp-analysis.exe"

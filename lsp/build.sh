#!/usr/bin/env bash
# Builds the X++ language server with the existing Catpp toolchain.
# Run from anywhere: bash lsp/build.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CATPP_BIN="${CATPP:-./build/catpp.exe}"
if [ ! -f "$CATPP_BIN" ]; then
    bash build.sh
fi

mkdir -p build/lsp
"$CATPP_BIN" lsp/src/main.xpp -g AetherC --emit-single -o build/lsp/main.c
"${CC:-gcc}" -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe \
    build/lsp/main.c lsp/support.c -o build/xpp-lsp.exe
echo "built build/xpp-lsp.exe"

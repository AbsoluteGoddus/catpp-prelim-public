#!/usr/bin/env bash
# Builds the X++ language server with the existing Catpp toolchain.
# Run from anywhere: bash lsp/build.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

if [ ! -f build/catpp.exe ]; then
    bash build.sh
fi

TRACE_FLAGS=()
for arg in "$@"; do
    case "$arg" in
        --progress|--progress=json|--profile|--profile=json) TRACE_FLAGS+=("$arg") ;;
        *) echo "lsp/build.sh: unknown option: $arg" >&2; exit 2 ;;
    esac
done

mkdir -p build/lsp
./build/catpp.exe check --emit c --use-c --single "${TRACE_FLAGS[@]}" -o build/lsp/main.c lsp/src/main.xpp
gcc -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe \
    build/lsp/main.c lsp/support.c -o build/xpp-lsp.exe
echo "built build/xpp-lsp.exe"

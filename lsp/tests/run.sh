#!/usr/bin/env bash
# Runs the scripted LSP client against build/xpp-lsp.exe.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
if [ ! -f build/xpp-lsp.exe ]; then
    bash lsp/build.sh
fi
python lsp/tests/test_lsp.py
python lsp/tests/test_stress.py

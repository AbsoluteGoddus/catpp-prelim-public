#!/usr/bin/env bash
# Rebuilds the X++ language server, copies it to the binary store and commits it there.
# Run from anywhere: bash lsp/ship.sh
# The store is never pushed (see its README.md).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

STORE="${CATPP_BINARIES:?set CATPP_BINARIES to the binary store folder}"

bash "$ROOT/lsp/build.sh" "$@"

if [ ! -d "$STORE/.git" ]; then
    echo "ship.sh: binary store is not a git repository: $STORE" >&2
    exit 2
fi

cp -f build/xpp-lsp.exe "$STORE/xpp-lsp.exe"

cd "$STORE"
if git diff --quiet -- xpp-lsp.exe; then
    echo "ship.sh: xpp-lsp.exe unchanged, nothing to commit"
    exit 0
fi

git add -- xpp-lsp.exe
git commit -q -m "Update xpp-lsp.exe binary" -- xpp-lsp.exe
echo "ship.sh: committed xpp-lsp.exe in $STORE"

#!/usr/bin/env bash
# Deterministic mutation fuzzer for generated X++ programs.
# Usage: bash stress/fuzz/run.sh [--count N] [--seed N] [--start N] [--jobs N] [--keep]
# Default: 2000 mutants. Logs: build/.fuzz/seeds.log, build/.fuzz/run.log
# One-command repro for mutant N: bash stress/fuzz/run.sh --seed N --count 1
set -u

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT" || exit 2

if ! command -v python3 >/dev/null 2>&1; then
    echo "fuzz: python3 is required" >&2
    exit 2
fi

exec python3 stress/fuzz/fuzz.py "$@"

#!/usr/bin/env bash
# Build the analysis engine and run its tests. Pass --timings to also print
# the per-query timing table for the showcase and a generated 5,000-line file.
set -euo pipefail
cd "$(dirname "$0")/../.."
bash analysis/build.sh
python analysis/tests/run_tests.py
if [ "${1:-}" = "--timings" ]; then
    python analysis/tests/run_timings.py
fi

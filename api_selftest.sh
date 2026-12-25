#!/usr/bin/env bash
# Builds and runs the embedding API self-test.
set -e
cd "$(dirname "$0")"
if [ ! -f build/catpp.exe ]; then
    bash build.sh
fi
./build/catpp.exe code/v0/api_selftest.xpp -g AetherC --emit-single -o /tmp/catpp_api_selftest.c
gcc -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe /tmp/catpp_api_selftest.c -o /tmp/catpp_api_selftest.exe
/tmp/catpp_api_selftest.exe

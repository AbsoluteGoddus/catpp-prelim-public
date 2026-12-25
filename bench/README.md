# Catpp performance benchmarks

Run the benchmark suite from the repository root:

```sh
bash bench/run.sh ./build/catpp.exe
```

`bench/run.sh` measures:

- Catpp compiler stages: self-compile to C, gcc on that C, tester compile, empty compile, comptime compile, and interpreter runs.
- Compiler scaling: compile time for generated files with 250, 1000, and 4000 functions.
- Compiled program performance: 7 benchmark programs built with `-g AetherC` and gcc `-std=c11`, each run 3 times and reporting the best time.
- Generated C is written to `build/bench/`.

The benchmark programs return `value % 251`, so a nonzero exit code is expected.

## Measured results (2026-12-22, Windows, gcc 16.2.0)

Baseline before the cached-binary build (historical: rXPP is retired and is no
longer part of the build or tests):

- rXPP debug bootstrap (`target/debug/rXPP.exe`): **21.5 minutes** (lead measurement; the local baseline run was interrupted).

After the cached-binary build, with the store binary in `build/catpp.exe`:

| Stage | Time |
|---|---:|
| Cached rebuild from changed source (`bash build.sh`) | **7.184 s** (Catpp 2.935 s, gcc 3.526 s, overhead 0.723 s) |
| No-op rebuild (source unchanged) | **0.638 s** |
| Catpp self-compile to C | 2.857 s |
| gcc on self-compiled C | 2.863 s |
| Catpp compile of `tests/tester.xpp` | 0.078 s |
| gcc on tester C | 0.392 s |

The build now uses only Catpp: `build.sh --full` copies the stored Catpp binary
and rebuilds Catpp by Catpp.

Comptime and interpreter:
- Empty program compile: 79 ms; empty `--interp`: 71 ms.
- 200,000-iteration interpreter benchmark: 226 ms.
- 20,000-iteration comptime loop compile: 91 ms (empty compile 79 ms).

Compiler scaling:
- 250 functions: 101 ms
- 1000 functions: 319 ms
- 4000 functions: 3190 ms

Compiled programs (compile C ms / gcc ms / best run of 3 ms):

| Benchmark | Catpp to C | gcc | Run |
|---|---:|---:|---:|
| arith | 89 | 347 | 860 |
| fib | 84 | 378 | 292 |
| structs | 99 | 383 | 773 |
| memory | 103 | 446 | 177 |
| strings | 89 | 367 | 187 |
| comptime | 91 | 366 | 71 |
| interp | 85 | 350 | 73 |

The full test suite passed with this compiler: `300 passed, 0 failed, 0 skipped`.

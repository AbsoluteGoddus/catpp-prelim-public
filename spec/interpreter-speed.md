# Interpreter speed

Measurement note, 2026-12-25. No compiler code changed. The only project
changes are four benchmark fixtures in the existing `tests/<name>/` layout
and this note.

## Results in brief

Catpp compiles `--interp` programs to an AST walk, not to C or bytecode.
The interpreter runs simple arithmetic at about **0.59 million loop
iterations per second**. A function call costs about **6.1 µs**. The
string/local case costs about **14.4 µs** per loop iteration.

The default C build (gcc `-std=c11 -O0`) is roughly **1,000 to 3,000 times
faster** than the interpreter on these programs.

The comptime stage of the self-compile is **not interpreter-bound**. In a
fresh timed copy of the current stage (`interp::comptime_pass_rt`), median
**237.2 ms** of 7 runs (round 7 median: 239.5 ms), the interpreter
`eval_expr` is entered **0 times**. About **64%** of the stage is a second
`process::analyze` after emitted declarations. Collection scans, merging,
and other walks make up the rest.

## Machine and method

- Machine: Intel Core i7-10700 CPU at 2.90 GHz, 8 cores and 16 logical
  processors, 128 GB RAM, Windows 11 Home (10.0.26300).
- Compiler: `build/catpp.exe` from commit `0305264` (Catpp v0 dev, the
  round 7 compiler, no compiler changes in this turn).
- C compiler: gcc 16.2.0 (MSYS2), `-std=c11 -O0`, same flags as the default
  `run --backend c` build. `--release` (`-O1`) was not measured.
- Benchmarks: 5 runs after one warm-up, median, from the repository root
  with `--no-cache`. Interpreter values in the tables are **net** times:
  gross `--interp` median minus the empty-program `--interp` median
  (19.8 ms). The empty `check --emit c` compile median is 22.3 ms and is used
  as the baseline for the comptime compile.
- Native values: each benchmark source was compiled to C with
  `check --emit c`, then compiled by gcc `-std=c11 -O0`. To remove Windows
  process-start noise, a small C harness calls the generated program's
  `main` as `bench_main` 50 times in one process (1,000 for the constant
  comptime program) and reports the median per call over 5 process runs.
  Direct executable runs include about 18-21 ms of process startup and are
  not used for the ratio.
- Comptime stage profile: the current self-compile C was generated with
  the current compiler, then a copy in the temp folder was instrumented
  with entry/exit timestamps and counters. Project files were not
  modified. Seven runs were taken; the table gives medians. Round 7
  counter files were no longer available, so the counters were recreated
  on the same stage.

## Programs

All four sources are in `tests/` in the existing test layout. Each test
uses `cmd` = `--interp` and checks the exit code shown below. The native
measurements compile these same sources with AetherC and gcc.

### 1. Arithmetic loop

`tests/interp_speed_arith_i/interp_speed_arith_i.xpp`:

```xpp
i64 sum_million() {
    i64 sum = 0;
    for (i64 a = 0; a < 100; a = a + 1) {
        for (i64 b = 0; b < 10000; b = b + 1) {
            sum = sum + 1;
        };
    };
    return sum;
};

i32 main() {
    return i32(sum_million() % 251);
};
```

The loop is nested because the comptime step limit is 100,000 per loop.
The nested loops execute exactly 1,000,000 inner iterations. Expected exit
code: 16.

### 2. Comptime arithmetic loop

`tests/interp_speed_comptime_i/interp_speed_comptime_i.xpp` is the same
loop marked `comptime`; `comptime i64 K = sum_million();` forces it to run
during compilation, and `main` returns `K % 251`. Expected exit code: 16.

```xpp
comptime i64 sum_million() {
    i64 sum = 0;
    for (i64 a = 0; a < 100; a = a + 1) {
        for (i64 b = 0; b < 10000; b = b + 1) {
            sum = sum + 1;
        };
    };
    return sum;
};

comptime i64 K = sum_million();

i32 main() {
    return i32(K % 251);
};
```

### 3. Call-heavy case

`tests/interp_speed_calls_i/interp_speed_calls_i.xpp` calls `add1`
1,000,000 times. Expected exit code: 136.

```xpp
i64 add1(i64 x) {
    return x + 1;
};

i32 main() {
    i64 sum = 0;
    for (i64 i = 0; i < 1000000; i = i + 1) {
        sum = sum + add1(i);
    };
    return i32(sum % 251);
};
```

### 4. String and local-variable case

`tests/interp_speed_strings_i/interp_speed_strings_i.xpp` builds a short
local character array string, copies three characters to locals, and
compares five characters, 200,000 times. Expected exit code: 204.

```xpp
i64 build_and_compare(i64 n) {
    i64 hits = 0;
    for (i64 i = 0; i < n; i = i + 1) {
        let buf = ['a', 'b', 'c', 'd', 'e', c8(0)];
        buf[0] = 'a';
        buf[1] = 'b';
        buf[2] = 'c';
        buf[3] = 'd';
        buf[4] = 'e';
        c8 a = buf[0];
        c8 b = buf[1];
        c8 c = buf[2];
        if a == 'a' && b == 'b' && c == 'c' && buf[3] == 'd' && buf[4] == 'e' {
            hits = hits + 1;
        };
    };
    return hits;
};

i32 main() {
    return i32(build_and_compare(200000) % 251);
};
```

The string case uses 200,000 iterations instead of 1,000,000 so the test
stays fast. One iteration builds an array literal, performs 5 array stores,
3 local reads, 5 character comparisons, and 4 `&&` operations.

## Timings

| Case | Work | Interpreter gross | Interpreter net | Per unit | Native C (`-O0`) | Ratio, interpreter / C |
|---|---:|---:|---:|---:|---:|---:|
| Runtime arithmetic | 1,000,000 iterations | 1721.6 ms | **1701.8 ms** | **1.70 µs/iter**, 588k iter/s | 1.56 ms | **about 1,090×** |
| Comptime arithmetic | 1,000,000 iterations | 1692.0 ms compile | **1669.7 ms** net compile | **1.67 µs/iter**, 599k iter/s | < 0.001 ms (folded to 16) | **about 1,070×** against the native arithmetic loop |
| Call-heavy | 1,000,000 calls | 6142.2 ms | **6122.4 ms** | **6.12 µs/call**, 163k calls/s | 1.98 ms | **about 3,090×** |
| String and locals | 200,000 iterations | 2902.1 ms | **2882.3 ms** | **14.4 µs/iter**, 69.4k iter/s | 1.10 ms | **about 2,630×** |

Notes:

- The comptime program's generated C has no loop. Its C run time per call
  in the harness is about 3 ns (constant 16). The 1,000,000 iterations move
  into compilation, where they cost 1.67 s.
- Running the comptime program with `--interp` also evaluates the comptime
  loop at compile time (net 1681.4 ms), then runs a trivial `main`.
- Gross `--interp` values include the fixed frontend cost of about 20 ms.
  Net values subtract that baseline.
- The ratio is against default `-O0` C. An `-O1` build (`--release`) was not
  measured and would be faster.

### Comptime stage in the self-compile

Instrumented `interp::comptime_pass_rt` during compilation of
`code/v0/main.xpp` to C. Median of 7 runs: **237.2 ms** (range 226.1-265.8
ms). Round 7 reported 239.5 ms for the same stage. Phase timings are setup
35.7 ms, phase 1 (globals) 10.7 ms, phase 2 (calls/traits) 39.5 ms, and the
post phase 152.8 ms.

| Part of `comptime_pass_rt` | Median | Share | Calls |
|---|---:|---:|---:|
| Second `process::analyze` after emitted declarations | 152.76 ms | 64.4% | 1 |
| `ct_collect_calls` flat scans | 19.48 ms | 8.2% | 2 |
| `merge_units` | 14.78 ms | 6.2% | 1 |
| `ct_check_string_emit` | 8.36 ms | 3.5% | 1 |
| `ct_process_call` wrapper | 0.66 ms | 0.3% | 2 |
| `register_program` | 0.11 ms | 0.0% | 1 |
| Other scans, ordering, trait/type-argument/local checks | 41.05 ms | 17.3% | - |
| Interpreter `eval_expr` | **0.00 ms** | **0.0%** | **0 entries** |
| Total | **237.20 ms** | 100% | |

The interpreter is entered 0 times during the self-compile comptime pass.
The two `ct_process_call` calls return before evaluating an expression, so
their 0.66 ms is wrapper work, not interpretation. The stage is dominated
by the second analysis after generated declarations, plus AST collection
and validation scans. This means speeding up `eval_expr` would not move
the self-compile comptime number.

For comparison, the same 1,000,000-loop work run through `eval_expr` in
the runtime interpreter takes 1.70 s, so the interpreter is fast enough for
small comptime expressions but costs about 1.7 µs per simple loop
iteration.

## Why the numbers are what they are

- **AST walk and per-node dispatch.** `eval_expr` and `exec_stmt` dispatch
  on `ast::NodeKind` for every statement and expression, index the AST node
  array, and recurse into children. A loop iteration pays for the loop
  condition, counter update, guard checks, and the body nodes again on each
  pass. There is no bytecode or native code between nodes.
- **Value representation.** `interp::Value` is a tagged struct with about
  160 bytes in the generated C (integer, float, string view, cell, struct
  handles, closure fields, and other members). Values are returned and
  copied by value and carry a tag check at each use. That is visible in the
  arithmetic loop: one `sum + 1` and one loop step cost 1.70 µs.
- **Function call cost.** A call evaluates its arguments, looks up the
  callee, creates a frame/scope, binds locals, copies the return value, and
  pops the scope. That adds about 4.4 µs over a plain loop iteration,
  giving 6.12 µs per call in the call-heavy case.
- **Statements and locals.** The string case has about two dozen statement
  and expression nodes per iteration (array literal, five stores, three
  local declarations/reads, five character comparisons, four `&&`
  operations). At 14.4 µs per iteration that is roughly 0.6 µs per node.
  Array indexing and local lookup add bounds/scope work on top of the
  per-node dispatch.
- **Native C.** The C build turns each loop into direct loads, branches,
  and calls at `-O0`. The same 1,000,000 arithmetic iterations take 1.56 ms,
  about 1,090 times less than the interpreter's 1.70 s.

## Checks

- Test suite: **570 passed, 0 failed, 0 skipped** (566 before this turn;
  four interpreter benchmark tests added).
- Demos: **20 passed, 20 required**.
- `bash selfhost.sh`: **stage 2 and stage 3 C are identical**, and the
  suite passed on the stage 2 compiler.

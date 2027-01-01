# Optimization log

All timings are on this Windows host, 16 jobs, local `bash` scripts only.
Unless noted, the self-compile numbers come from:

```sh
CATPP_BUILD_TIMING=1 ./build/catpp.exe build code/v0/main.xpp --release --use-c -o /tmp/prof.exe
```

The default build path uses the IR generator, which does not print the frontend
breakdown line; `--use-c` forces the direct C path used for phase profiling.
The compiler work is the same up to code generation.

## Baseline (HEAD `a13320e`)

Warm no-op build (`bash build.sh`, source unchanged): ~0.7 s wall (0.533 s on a
recheck before round 1).

Self-compile with the direct C path, cache on:

| Metric | ms |
|---|---:|
| catpp total | 57 266 |
| gcc | 12 375 |
| link | 813 |
| total | 70 454 |

Frontend breakdown:

| Phase | ms |
|---|---:|
| load includes | 219 |
| analyze | 953 |
| typeof | 47 |
| comptime | 54 594 |
| prove | 16 |
| emit | 500 |
| hash | 937 |

Probe inside `comptime_pass_rt` (temporary `CATPP_OP_PROFILE` timing, removed
before the optimization commit):

| Section | ms |
|---|---:|
| total `comptime_pass_rt` | ~52 600 |
| merge units | 31 |
| setup (types/scopes/name tables) | ~0-16 |
| phases (globals + calls + post checks) | ~52 450 |
| second `process::analyze` | 157 |
| post reanalysis cleanup | 0 |
| phase 2 assignment pre-scan (`need_assigns`) | 49 391 |
| phase 2 call rounds (collect/sort/process) | ~47 |

The earlier expectation that the second `process::analyze` was the biggest
comptime cost was wrong for the current tree: it is only ~0.2 s. The dominant
cost was the phase 2 `need_assigns` scan: for every `Assign` node it called
`Interp::ct_is_ref_alias`, which rescans the whole merged unit looking for a
matching reference `Let`. That made the scan roughly `O(assigns * unit_length)`
(plus the linear `ctnames` lookup).

## Round 1: precompute comptime/alias name sets for the assignment scan

Commit: `2d773ac`.

Change: in `code/v0/interpreter/interp/comptime.xpp`, the phase 2
`need_assigns` pre-scan now builds:

- a hash set of `ctnames` (same open-addressing pattern and hash as the
  existing `fnkeys`/`fnvals` table), and
- the list of local reference-alias names once by scanning `Let` nodes with a
  `&` type that alias a comptime global root.

Each `Assign` root is then checked against the hash set and the alias list,
instead of calling `ct_is_ref_alias` per assignment. The original linear scan
remains as a fallback when table allocation fails. Diagnostics and AST mutation
are unchanged; `ct_check_assigns` and `ct_scan` still use the old helpers.

After (same command, cache on):

| Metric | Baseline | After | Change |
|---|---:|---:|---:|
| catpp total | 57 266 ms | 2 469 ms | -54 797 ms (~23x faster) |
| gcc | 12 375 ms | 4 656 ms | load-dependent |
| link | 813 ms | 656 ms | load-dependent |
| total | 70 454 ms | 7 781 ms | -62 673 ms (~9x faster) |
| comptime | 54 594 ms | 313 ms | -54 281 ms (~174x faster) |
| load | 219 ms | 328 ms | noise |
| analyze | 953 ms | 891 ms | -62 ms |
| typeof | 47 ms | 31 ms | -16 ms |
| prove | 16 ms | 15 ms | -1 ms |
| emit | 500 ms | 485 ms | -15 ms |
| hash | 937 ms | 391 ms | -546 ms |

All frontend phases after the change are under 1 second; comptime is no longer
the dominant phase. gcc and link times vary with machine load.

Gate results for round 1 (`2d773ac`): build pass; tests 966 passed; examples
36 passed; run_examples 13 passed (all checks); parity examples 22/22 match;
parity demos 21 match + 1 match_timeout; parity stress 493/493 match; parity
tests 964 match + 1 known `ir_unlowerable_loud_c` mismatch, 0 other
mismatches/timeouts; selfhost 966 passed and stage2 == stage3 C.

## Round 2: cache operator-pass marker and destructor lookups

Commit: `5351ecc`.

Fresh profiling after round 1 used temporary probes again (removed before the
commit). In the first `process::analyze` call:

- total analyze: ~734-1031 ms (noise under load)
- `check_operators`: ~625-875 ms
  - first diagnostic `walk_stmt` pass: ~609-875 ms (early return because the
    first pass sees diagnostics that the later reanalysis replaces)
  - second lowering pass: ~125-187 ms
- inside the walk pass: `convert_call_args` ~468 ms, `check_member` ~63 ms,
  `infer` ~78 ms over ~309k calls.

The hot helpers were `OperatorPass::has_marker` and `type_has_dtor`. Both
scanned all `prog.syms` on every call. `has_marker` loops every symbol to find
`PKExtend` entries, and `type_has_dtor` loops every symbol for a matching
`PSDtor` function. `convert_call_args` -> `check_call_ownership` calls these
for every non-scalar argument, so the pass repeated the full symbol scan many
times.

Change in `code/v0/compiler/process/operators.xpp`:

- Build an `OpMarkerCache` once per `check_operators` call.
- Precompute a `prog.len + 1` destructor flag array (one symbol scan) and the
  small list of `PKExtend` target names with `Copyable` / `Moveable` /
  `Sendable` bits.
- `has_marker`/`type_has_dtor` use the cache when present; the original scans
  remain as fallback when the cache is null (other `OperatorPass` callers) or
  allocation fails. Diagnostics and AST mutation are unchanged.

Self-compile with the direct C path (same command, cache on):

| Metric | Round 1 profile | Round 2 profile | Change |
|---|---:|---:|---:|
| analyze | 891 ms | 454 ms | -437 ms (~49% faster) |
| load | 328 ms | 171 ms | cache warmth |
| typeof | 31 ms | 46 ms | noise |
| comptime | 313 ms | 282 ms | -31 ms |
| prove | 15 ms | 15 ms | - |
| emit | 485 ms | 500 ms | noise |
| hash | 391 ms | 110 ms | cache warmth |
| catpp total (warm cache) | 2 469 ms | 1 578 ms | -891 ms (~36% faster) |

Warm no-op `bash build.sh` after round 2: ~0.57 s wall.

Gate results for round 2 (`5351ecc`): build pass; tests 966 passed; examples
36 passed; run_examples 13 passed (all checks); parity examples 22/22 match;
parity demos 21 match + 1 match_timeout; parity stress 493/493 match; parity
tests 964 match + 1 known `ir_unlowerable_loud_c` mismatch, 0 other
mismatches/timeouts; selfhost 966 passed and stage2 == stage3 C.

## Round 3: reuse operator-pass call scratch buffers

Commit: `ce3873f`.

After round 2, a warm direct-C self compile still spent about 450-500 ms in
`analyze`. `OperatorPass::convert_call_args` allocated candidate, argument and
parameter arrays from the arena on every call, and it collected candidates and
inferred receiver types even for calls with zero arguments, only to return at
`if na == 0`. The operator pass also runs per unit, so the same scratch storage
can be reused.

Change in `code/v0/compiler/process/operators.xpp`:

- Add `scratch_cand` (32 `u32`), `scratch_aids` (64 `u32`) and `scratch_pts`
  (64 `String::View`) to `OperatorPass`, allocated lazily once per pass and
  initialized to null at all four `OperatorPass` construction sites.
- Collect real arguments first and return before candidate collection or
  receiver inference when there are no arguments.
- No AST shape, diagnostics, overload resolution or tie-breaking changes.

Self-compile with the direct C path (cache warm, three runs after rebuild):

| Metric | Round 2 profile | Round 3 profile | Change |
|---|---:|---:|---:|
| analyze | 454 ms | 391-407 ms | ~-48 ms (~11% faster) |
| load | 171 ms | 156-172 ms | cache warmth |
| typeof | 46 ms | 31-47 ms | noise |
| comptime | 282 ms | 235-281 ms | noise |
| prove | 15 ms | 15-16 ms | - |
| emit | 500 ms | 407-422 ms | system load |
| hash | 110 ms | 93-94 ms | cache warmth |
| catpp total (warm) | 1 578 ms | ~1 422 ms | ~-156 ms |

Gate results for round 3 (`ce3873f`): build pass; tests 966 passed; examples
36 passed; run_examples 13 passed (all checks); parity examples 22/22 match;
parity demos 21 match + 1 match_timeout; parity stress 493/493 match; parity
tests 964 match + 1 known `ir_unlowerable_loud_c` mismatch, 0 other
mismatches/timeouts; selfhost 966 passed and stage2 == stage3 C.

## Round 4: defer ownership safety checks (rejected, no win)

Candidate: in `OperatorPass::check_call_ownership`, stop computing
`op_node_in_safe` and `arg_is_move_call` once per call. Compute them only in
the branches that need them.

Measured in a temporary copy against the round 3 scratch-only compiler under
the same load, 6 alternating runs of the direct-C self compile:

| Variant | analyze (ms) |
|---|---:|
| round 3 scratch only | 531 (median of 516-593) |
| scratch + deferred checks | 562 (median of 547-594) |

The change was slightly slower: multiple arguments in one call can each walk
the ancestor chain again, while the old code cached the flag once per call.
Rejected; no commit, tree unchanged.

## Round 5: bulk-copy combined AST nodes with memcpy (rejected, no win)

Candidate: replace the element-by-element node copy in
`aetherc::combine_units` with `memcpy` followed by the pointer-offset loop.

Measured in a temporary copy with a probe around `generate_impl`, 3 runs each
under the same load:

| Variant | combine_units (ms) |
|---|---:|
| original loop | 47, 47, 47 |
| memcpy + fixup | 31, 47, 47 |

The median is unchanged at 47 ms. The extra memory pass offsets any copy
speedup, so this is not a measurable win. Rejected; no commit, tree unchanged.

Two rounds in a row (rounds 4 and 5) found no measurable win, so optimization
stopped here.

## Final state

Commits: `2d773ac` (round 1), `5351ecc` (round 2), `ce3873f` (round 3).

Final measurements on this host, after all round 3 gates passed and generated
test files were cleaned. Host load varies, so the final direct-C self compile
is shown as a warm range (two consecutive runs with cache on):

| Metric | Baseline | Final |
|---|---:|---:|
| Warm direct-C self compile, catpp total | 57 266 ms | 1 703-1 813 ms (~33x faster) |
| Warm direct-C self compile, full total | 70 454 ms (gcc 12 375, link 813) | 1 703-1 813 ms (warm cache) |
| analyze | 953 ms | 485-531 ms (~2x faster) |
| load | 219 ms | 218-219 ms |
| typeof | 47 ms | 47 ms |
| comptime | 54 594 ms | 312-359 ms (~150-175x faster) |
| prove | 16 ms | 16 ms |
| emit | 500 ms | 515 ms (load-dependent; 407-422 ms in the quieter round 3 profile) |
| hash | 937 ms | 94-110 ms |
| Warm no-op build (`bash build.sh`) | ~0.7 s wall | 0.680 s wall |
| Full build (`bash selfhost.sh` -> `build.sh --full`) | not recorded in baseline log | 112 033 ms measured timing (`catpp=64 453`, `gcc=10 656`, `link=704`; dominated by rebuilding from the stored baseline binary) |
| Test suite | 966 tests | 966 passed, 0 failed, 0 skipped |

The full gate set after round 3: build pass; tests 966 passed; examples 36
passed; run_examples 13 passed; parity examples 22/22 match; parity demos 21
match + 1 match_timeout; parity stress 493/493 match; parity tests 964 match +
1 known `ir_unlowerable_loud_c` mismatch; selfhost 966 passed with stage2 ==
stage3 C.

Candidates not worth doing now:

- `ct_check_assigns` and `ct_scan` still call `ct_is_ref_alias` and linear
  `ctnames` scans, but only on diagnostic-heavy paths; no measured hot build
  or test path hits them.
- A single-pass emitter rewrite (deferred typedefs or pre-scan) could save
  about 200 ms of emit, but it is a large, risky change to generated C order
  and needs byte-identical C checks across all inputs.
- Cache key hashing (SHA-256 of generated C) and include loading are already
  small on a warm cache.
- The `gcc` and link parts and the stored-baseline stage of a full rebuild
  dominate wall time and are not compiler-frontend costs.

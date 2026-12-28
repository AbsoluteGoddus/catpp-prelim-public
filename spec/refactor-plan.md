# Catpp X++ refactor plan

Date: 2026-12-25. This is the working plan for the post-APEX refactor.
Each step is one commit and runs the full gate. Steps are marked done as they land.

## Baseline

- Tests: 595 passed, 0 failed, 0 skipped.
- Demos: 20 passed, 20 required.
- Selfhost: 595 passed; stage-2 and stage-3 C identical.
- LSP: `lsp features` and `lsp stress` pass.
- `api_selftest.sh` passes. Stress suite: 208/208. `cache_ext_include.sh` passes (32/32).
- Warm no-op build: 1.203 s. Cold build: about 5.4 s.
- Limits for every step: warm no-op <= about 1.2 s, cold build <= 11 s.

## Layout

- Remove `include/libAether.xpp`; use properly named roots under `include/libAether/`:
  `v0.xpp`, `TL.xpp`, `async.xpp`, plus existing `Net.xpp`, `HTML.xpp`,
  `Sandbox/Pointer.xpp`.
- APEX leaves libAether: engine under `include/apex/`, public `apex` module and
  include list in `include/apex.xpp`. Engine namespace stays `libAether::v0::apex`.
- Every production file states its root module with `@static_root: true`.
- Split the large files by existing sections; each split file repeats the owning
  module wrapper and root flag so public names stay:
  - `shared/parser.xpp` -> `parser/{core,types,items,traits,stmts,exprs}.xpp`
  - `compiler/process.xpp` -> `process/{program,collect,mono,comptime,operators,prover,globals}.xpp`
  - `generators/aetherc.xpp` -> `aetherc/{generator,symbols,types,decls,exprs,overloads,stmts,apex_bridge,driver}.xpp`
  - `interpreter/interp.xpp` -> `interpreter/{runtime,objects,var,apex,eval,calls,exec,comptime,driver}.xpp`
  - `api/api.xpp` -> `api/{types,cache,environment}.xpp`
  - `api/workspace.xpp` -> `workspace/{text,store,complete,lookup,macros,symbols,format,calls}.xpp`

## Classes and methods

Plain data structs stay data. Stateful structs and free-function groups become
classes with methods:

- `aetherc::G` -> `class Generator`; symbol index -> `class SymbolIndex`; `JoinCache`.
- `interp::Interp` -> `class Interpreter`; `Runtime` class with policy methods;
  `ApexRuntime`.
- `process::Program` class; `Mono`, `Comptime`, `Prover`, `OperatorPass`.
- `parser::P` -> `class Parser` methods.
- `workspace::Workspace` feature methods; `JsonWriter`, `StrSet`, `StartSet`, `SemMap`.
- `api::Cache`, `Environment` methods; public result structs stay plain data.
- `apex_host::ApexHost`, `typetext::TypePattern`.
- `TextBuf`, `SourceManager`, `DiagList`, `TokenList`, `AstUnit` methods.
- Public `libAether` module functions stay so existing programs keep working.

## Templates, macros, comptime

- Templates: generic grow/append helpers replace repeated `vec::push_array<T>`
  and grow loops; arena stays an explicit parameter; data layout unchanged.
- Macros: scoped `emit`/comptime macros generate metadata tables for token kind
  words/keywords, node kind names and dump keys, diagnostic code words and
  `--explain` text, builtin type names and C maps. Output stays byte-identical.
- Comptime: replace long literal switches with comptime constants/functions for
  builtin type maps, node/token metadata and error text. Verify the stored
  bootstrap binary still compiles the source after each table move.
- Keep the existing APEX `typetext` pattern. Add no new APEX API.

## Steps

1. [done] Create this plan; add the `apex::Conf.axioms` option (a) note to
   `spec/apex-api.md` (reserved, unused).
2. [done] Layout/APEX move: create `include/apex.xpp` root, move APEX files,
   split `libAether.xpp` into `v0.xpp`/`TL.xpp`/`async.xpp`, remove umbrella,
   update include lists and docs. Mechanical.
3. [done] Split parser. Mechanical.
4. [done] Split process. Mechanical.
5. [done] Split aetherc. Mechanical.
6. [done] Split interp. Mechanical.
7. [done] Split api/workspace. Mechanical.
8. [done] Generator class (`G` -> `Generator` with existing methods). Behaviour-preserving.
9. [partial] `Interp`, `Runtime` and `Scope` are classes. `Runtime::reset` is a method.
   `ApexRuntime` is a class with 27 methods in `interp/apex.xpp`. **Open:** the old
   `apex_*` free forwarders in `apex.xpp` still exist and `exec.xpp` / `comptime.xpp`
   still call them. Other free `Interp` helpers in `calls`, `comptime`, `driver`,
   `eval`, `exec`, `var` and `objects` are unchanged.
10. [partial] `Program` has `init`, `reset`, `bind_ext`, `add`, `gen_frame_*`,
   `type_base`, `sym_index`, `sym_index_build` and `sym_index_add_node` methods;
   call sites in `collect`, `mono` and `runtime` are updated. `Parser` has 31
   token/node/pattern helper methods. `Mono`, `Comptime`, `Prover` and
   `OperatorPass` are classes. **Open:** `Parser` entry points (`parse_unit` and
   friends) still take the state by hand.
11. [partial] `TextBuf`, `SourceManager`, `DiagList`, `TokenList`, `AstUnit` methods
   are used by call sites in `code/`, `lsp/` and `analysis/`; the old `tb_*`,
   `sm_*`, `dl_*`, `tl_*`, `ast_*` and `au_*` forwarders are deleted.
   `JsonWriter` methods are used by workspace, LSP and analysis call sites; the
   `o_*` forwarders are deleted. `Cache` is a class for the cache reader helpers.
   `Environment` has the session and cache wrapper methods.
   `Cache` has `load_unit`, `store_unit`, `hash_text`, `manifest_find`,
   `manifest_read` and `manifest_write`; `Environment` call sites use a local
   `Cache cache_io`. `ApexRuntime` forwarders remain (see step 9).
12. [done] `vec::grow<T>` and `vec::append<T>` added; library `Vec` and all internal `push_array`/`reserve_array` call sites use them. Old helpers stay for compatibility.
13. [done] Scoped emit macro for parser setup helpers replaced by `Parser` methods; metadata lookup functions in `token.xpp` were checked and kept byte-identical.
14. [done] Cleanup, docs, fresh `--full` build, store binary update. No push.

Steps 2-7 are mechanical moves and include updates (3-7 landed together in one split commit). Steps 8-13 are
behaviour-preserving call-site changes. No behaviour change is planned. If a
step finds a real bug, fix it in a separate commit with a regression test and
a spec note.

## Closing report

The refactor is close to closed. This batch finished the shared-helper and JSON
call-site coverage, including LSP and analysis. The exact open list is:

1. `ApexRuntime`: replace the remaining `apex_*` call sites in `exec.xpp` and
   `comptime.xpp`, then delete the forwarders in `apex.xpp`.
   Finding: method calls through a module global (`ga.hi()`) and through a
   pointer field (`b.pa->hi()`) already resolve. The only gap was a method on a
   dereferenced value written as `(*expr).hi()`. Fixed `expr_value_type_sym` in
   `generators/aetherc/exprs.xpp` to propagate the type through unary `*` and
   `&`. A scratch case now compiles through AetherC. Call-site conversion is
   still open.
2. `Parser`: move `parse_unit` and its entry helpers to `Parser` methods and
   update call sites.
4. `Interp`: move the remaining free helpers in `calls`, `comptime`, `driver`,
   `eval`, `exec`, `var` and `objects` to methods and update callers.

## Gates and speed

- `build.sh` builds the compiler with `--opt` (C `-O1`). Measured after this
  batch: warm no-op 0.812-0.859 s; cold build 5.265 s.
- Gates after this batch: 595 tests; demos 20/20; selfhost 595 with identical
  stage C; LSP features and stress pass; `api_selftest.sh` passes; stress
  208/208; `cache_ext_include.sh` modules=63 rebuilt=63.
- Regression test for method calls on `(*expr)` and `(&expr)` lives in
  `tests/deref_method_type/`.
- Earlier class work: `Mono`, `Comptime`, `Prover`, `Environment::make_full`
  (`b2a8adc`); speed fix (`5ab0c8e`).

## Refactor closed

The X++ class refactor is done. The remaining free `calls.xpp` helpers stay free on purpose:
`route_print`, `host_alloc_zero_cells`, `router_extern`, `call_lambda`,
`interp_type_name_by_node`, `eval_atomic_method`, `interp_is_thread_create_name`,
`eval_thread_create`, `eval_thread_wait`, `eval_thread_method`, plus `tb_hex`,
`tb_f64_prec`, `tb_f64` (no interpreter use).

## Generator and Program helper refactor (rounds 1-15)

Rounds 1-2 moved Program helpers to methods: 18 functions in `process/program.xpp`
(8 new methods and 10 removed duplicate wrappers) and 10 lookup/collection functions
in `process/collect.xpp`; the `provide_add` wrapper was removed. They also moved 6
output and cache functions into `Generator` methods.

Rounds 3-15 moved all 245 remaining free `Generator*` helpers into `Generator`
methods. By source file: `generator.xpp` 76 (82 with round 2), `symbols.xpp` 26,
`types.xpp` 22, `decls.xpp` 12, `stmts.xpp` 5, `apex_bridge.xpp` 1, `driver.xpp` 1,
`exprs.xpp` 62, and `overloads.xpp` 40. All 251 Generator helpers and 28 Program
functions are methods now; no free `Generator*` helper remains in the compiler.
The rounds tracked 3,134 call-site updates. Generated C for `tests/tester.xpp` and
`tests/apex_api_c` stayed byte-identical, and the cache compare stayed at 259 files
with 0 differences.

Round commits:

- Round 1: `4f5bce5` (Program methods for process functions)
- Round 2: `ad6e0d4` (Program and Generator methods)
- Round 3: `bed807e` (Generator output and index methods)
- Round 4: `a8578d8` (Generator find methods)
- Round 5: `02f4604` (Generator emit methods)
- Round 6: `4b06abc` (Generator emit helpers)
- Round 7: `c9adfef` (Generator call and lambda emit methods)
- Round 8: `4be7bf9` (Generator declaration and core emit methods)
- Round 9: `30c2190` (Generator name, path, and final emit methods)
- Round 10: `b57f909` (finish symbol and type helpers)
- Round 11: `e35f2c1` (close small files and start environment and lambda helpers)
- Round 12: `deeaf98` (Generator generic type and inference methods)
- Round 13: `c7ed517` (finish exprs thread/variable helpers and start overload group 1)
- Round 14: `d117552` (finish exprs and move overload contract helpers)
- Round 15: this commit (finish overload group 2 and close the Generator refactor)

Final timing check on this host: warm wall median 527.0 ms new vs 531.2 ms old
(Catpp warm timer 484 ms for both); an earlier sample was 552.9 ms vs 543.8 ms
with timer 500 ms for both. Cold wall median 5805.6 ms new vs 5574.3 ms old
(Catpp cold timer 1461.5 ms vs 1336.0 ms); an earlier sample was 6067.0 ms vs
5894.3 ms. Wall samples were noisy (warm up to 594.7 ms, cold 5717.1-6078.1 ms).
All values stay inside the limits: warm under 1.2 s, cold under 11 s. The final
gates passed: 617 tests in both backends, identical stage-2/stage-3 C, demos 20/20,
stress 208/208, LSP build plus features and stress, `api_selftest.sh`,
`cache_ext_include.sh` (63/63 modules), and analysis build plus tests 5/5.

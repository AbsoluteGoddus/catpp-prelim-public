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
9. [partial] `Interp`, `Runtime` and `Scope` are classes; `Runtime::reset` is a method. Free interpreter helpers and `ApexRuntime` remain open.
10. [partial] `Program` is a class with its methods. `Parser` is now a class with 31 token/node/pattern helper methods; the token pattern parse helpers stay free. `Mono`, `Comptime`, `Prover` and `OperatorPass` classes remain open.
11. [partial] `typetext::Pattern`, `ApexHost` (renamed from `ApexState`; file read, pattern register, token match and AST match are methods; factory stays free), `StartSet`, `StrSet` and `SemMap` have methods. `JsonWriter`, `Cache`, `Environment` method pass, and the `TextBuf`/`SourceManager`/`DiagList`/`TokenList`/`AstUnit` helper pass remain open.
12. [done] `vec::grow<T>` and `vec::append<T>` added; library `Vec` and all internal `push_array`/`reserve_array` call sites use them. Old helpers stay for compatibility.
13. [done] Scoped emit macro for parser setup helpers replaced by `Parser` methods; metadata lookup functions in `token.xpp` were checked and kept byte-identical.
14. [done] Cleanup, docs, fresh `--full` build, store binary update. No push.

Steps 2-7 are mechanical moves and include updates (3-7 landed together in one split commit). Steps 8-13 are
behaviour-preserving call-site changes. No behaviour change is planned. If a
step finds a real bug, fix it in a separate commit with a regression test and
a spec note.

## Notes

- The split raised the split-module count to 63. `catpp_cc_link` in
  `include/csupport.h` used a fixed 4096-byte command buffer, so it now builds
  the link command in a `malloc` buffer sized from its input.
- The compiler root includes `include/apex/engine.xpp` (engine only) so the
  compiler build does not pull the `Var` runtime helpers and keeps split output.
- Final gates after steps 9-13 batch: 595 tests; demos 20/20; selfhost 595
  with identical stage C; LSP features and stress pass; `api_selftest.sh`
  passes; stress 208/208; `cache_ext_include.sh` modules=63 rebuilt=63;
  warm no-op 1.203 s (63 modules); cold build 6.125 s.
- Next turn: remaining items are `ApexRuntime`, pass classes (`Mono`,
  `Comptime`, `Prover`, `OperatorPass`), `JsonWriter`, `Cache`, the
  `Environment` method pass, remaining `Interp`/shared helper methods, and
  the remaining `Program`/parser entry points.

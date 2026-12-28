# 10 — Chat handoff summary

Date: 2026-12-19. This file lets a new Freebuff chat continue the work.

Note: these notes are historical. rXPP is retired and is no longer part of
the build or tests. Catpp now builds itself from the stored binary in
`../catpp_binaries`.

## Goal

Plan Catpp before writing code. Catpp is an X++ compiler and interpreter,
written in X++. It lives in its own repository: `E:\Dev\Catpp\`.
The bootstrap is the stored Catpp binary in `../catpp_binaries`.
rXPP is no longer part of the build or tests.

The plan is in `E:\Dev\Catpp\spec\drafts\v0\` (this folder), split over
several `.md` files. The user wants a competent compiler and interpreter
project, not a quick hack. Plan first, build later.

## User working rules

- Write brief, simple English (ASD-STE100). Short sentences, active voice,
  common words. No jargon without an explanation.
- Do only what the user asked. Batch reads, edits and checks.
- Ask about syntax and semantics before adding new features.
- Do not commit `.idea/`, `dump/`, or generated `demo*.c` / `demo*.exe`.
- The user said: "For now let's just plan until most stuff is planned."

## Environment

- Windows, Git Bash. Use forward slashes; the E: drive is `/e/` in Git Bash.
- rXPP build: `cargo build`. Run: `target/debug/rXPP.exe <file.xpp> --run`.
  Tests: `cargo test` (196 tests passed at last check).
- rXPP: branch `parser-rewrite`, HEAD `ccfbcbe`. No rXPP files were changed
  by this chat. Working tree clean except untracked `.idea/`, `dump/`,
  `FREEBUFF_CHAT_CONTINUATION_2.md`.
- rXPP language spec: `C:\Users\absol\RustroverProjects\rXPP\stddoc\language-spec.md`
  (read §3.8 type checking and §9 feature register).
- rXPP state notes: `C:\Users\absol\RustroverProjects\rXPP\FREEBUFF_CHAT_CONTINUATION_2.md`.
- APEX spec: `C:\Claude-Memory\projects\apex-spec.md` (typed PEG-like
  pattern system, compiled APEX program, forward refs, `where`, raw blocks; future
  library, not in v0).
- rXPP does not have `sizeof`/`alignof` yet. It does have
  `module name { ... };`.

## Decisions agreed with the user

Language and scope:
- Allocators from the start. v0 has one concrete `Arena` behind a generic
  `Allocator` extension. All code takes an allocator.
- Allocation failure uses a result type, a compiler error, and mitigation
  attempts (for example, several allocation tries).
- Extensions are in v0, in the form
  `extension Queue { ... }; extend CircularQueue by Queue;`.
- `enum struct` is required in v0. `struct` is in. `class` and `enum class`
  are not handled by v0.
- `sizeof`/`alignof` are compiler builtins lowered per type, plus typed
  allocator helpers on top. Can change later.
- Two separate things: what Catpp **can use** to build itself (everything
  rXPP offers, plus small rXPP tweaks as we use it) and what Catpp
  **supports** as a compiler (the v0 subset).

Structure:
- Separate project at `E:\Dev\Catpp\`. It does not mix files with rXPP.
- Separate library, compiler and interpreter. Compiler and interpreter share
  parts (lexing, parsing, source manager, tokens, AST, diagnostics).
- Compiler is split into Lexing, Parsing, Processing and Generation.
- Generator is fully detached from compiler and interpreter. Both act on the
  AST at first. The generator only acts on the AST.
- Code is X++ modules. Catpp uses `module name { ... };` blocks. Modules are
  core to the language.
- Standard library is `libAether`, with modules under `libAether::v0::*`.
  The allocator lives in `libAether`.
- Interpreter executes the AST first. Later, comptime runs through the
  interpreter library (not rXPP's C-run method).

CLI and errors:
- CLI: `catpp <!file> [-g <!generator>] [-o <!output_file>]`.
  With no generator, Catpp dumps tokens and/or AST via `--dAST` / `--dToken`.
  `--run` runs the program; with no generator it is an error.
- Generator names: `AetherC` for C, `AetherLLVM` for LLVM IR.
- Error format follows rXPP (`error[E####]` layout, example
  `error[E2003]: expected ';', found '}'`), but Catpp owns its own code table.
- Code ranges: E1xxx lexer, E2xxx parser, E3xxx names/scopes/modules/includes,
  E4xxx types/generics/extensions/comptime, E5xxx AetherC, E6xxx AetherLLVM.
  Runtime and warnings ranges are still open.
- Parser keeps the full token array and source spans, for later `emit`
  macros and APEX.

v0 subset: scalars, pointers, refs, `c8*`, pointer/count arrays, structs with
methods, plain enum, `enum struct`, modules, namespaces, globals/`let`,
control flow, `using`, `extern("C")` / `@c_include` / `@c_link`, generics with
explicit `<...>`, overloading, extensions, function pointers.

Out or later: `class`, `enum class`, member pointers, comptime, dynamic
`@include`, `emit` / `typeof`, IR.

Milestones (see `08-milestones.md`): M0 rXPP gaps probe, M1–M3 frontend,
M4 processing + AetherC, M5 interpreter on AST (what M5 means was asked and
agreed), M5b IR (deferred; proposed typed CFG per function), M6 self-host,
M7 Catpp features. IR history research (Rust MIR and Zig ZIR/AIR) is in
`02-pipeline.md`, with sources.

## Current state

- Only planning for Catpp. No Catpp code is written yet.
- 12 plan files exist in `E:\Dev\Catpp\spec\drafts\v0\`:
  `README.md`, `01-layout.md`, `02-pipeline.md`, `03-allocators.md`,
  `04-cli.md`, `05-errors.md`, `06-language-v0.md`, `07-macros-apex.md`,
  `08-milestones.md`, `09-open-questions.md`, `11-formats.md`,
  `error-catalog.md`. Plus `code/return.xpp` and `code/tour.xpp` (tour uses
  every rXPP feature; runs with rXPP, exit 0).
- rXPP was edited on 2026-12-19: file = implicit module named by stem
  (`test::*`), `@static_root: true`, nested modules, included files as
  modules. `cargo test`: 206 passed.
- Format experiment done with granite4.1:3b and :8b (no chat memory): human
  tree vs JSON Lines for agents; results in `11-formats.md`.
- Each decision is marked `[agreed]`, `[proposed]` or `[open]`.
- `10-rxpp-gaps.md` is planned but not created yet.

## Open questions (in `09-open-questions.md`)

All 7 questions were answered on 2026-12-19 (see `09-open-questions.md` for
the answer record):

1. Result type: `Result<T, E>` from `code/return.xpp` + `AllocatorError`.
2. Mitigation: two contracts, `Allocator` and `RetryingAllocator`; the
   attempt count is the comptime global `ALLOC_RETRY_ATTEMPTS`.
3. Dumps with `-g`: side files `<stem>.tokens.txt` / `<stem>.ast.txt`.
4. Runtime range `R1xxx`, warnings `W1xxx`.
5. `enum struct`: rXPP rules + exhaustive `switch` error; `default:` allowed.
6. `@static_include`: allowed; used like `#include ""` in C++.
7. `Allocator`: `require` alloc/resize/free, `provide` reset, `define`
   typed helpers.

## Next step

1. Get answers to the second set of questions in `09-open-questions.md`
   (dump view flag, `main` spelling, v5 JS compiler details, C router shape,
   `print` format, rXPP module edge cases, stdlib lookup).
2. Start M0 (the user gives the go-ahead): write rXPP probe programs (file
   I/O, malloc, strings, arrays, sizeof, extensions, generics, modules,
   opaque C pointers, `@static_include`, argc/argv), record the results in
   `10-rxpp-gaps.md`, and fix needed gaps in rXPP.
3. Then start M1 in `E:\Dev\Catpp\` (`code/v0/main.xpp`, `include/`,
   `tests/tester.xpp`).

## Update — implementation progress (2026-12-19, later)

Built and verified v0 foundation (rXPP `cargo test`: 211 passed):
- `include/`: `csupport.h`, `libAether.xpp` (alloc, mem, str, vec, io, print).
- `code/v0/shared/`: text, source, diag, token, lexer, ast, parser, dump
  (human + agent views from `11-formats.md`).
- `code/v0/cli.xpp`, `code/v0/main.xpp`: dumps, diagnostics, `--explain`,
  `-g AetherC`, `-g AetherC --run` (builds C with gcc/CC and runs it,
  forwards args after `--` and the exit code).
- `code/v0/generators/aetherc.xpp`: C generator for core v0 subset (modules,
  structs + methods, enums, enum struct + switch, globals, refs/pointers,
  control flow, extern C, @c_include, sizeof, print router -> printf).
- `code/v0/interpreter/interp.xpp`: AST interpreter (same core subset,
  extern C router for print/printf/puts/strlen/abs, runtime errors R100x).
  NOT yet wired into the CLI.
- `tests/tester.xpp`, `build.sh`, 29 test folders: `build/tester.exe
  build/catpp.exe tests` -> 29 passed, 0 failed.
- Selftests: `m1_selftest.xpp`, `frontend_selftest.xpp`, `gen_selftest.xpp`,
  `interp_selftest.xpp` all pass with rXPP.

Deviations forced by rXPP (recorded in code comments):
- Extension names are contracts, not types: real code passes `Arena&`
  (concrete) or generic `<A: type>`; typed alloc helpers are module generic
  functions `arena_alloc_type<T>` / `alloc_type<T, A>`, not `define` methods.
- `ALLOC_RETRY_ATTEMPTS` is a plain runtime global for now (`comptime` global
  in an included file fails in rXPP).
- `Result<T*, E>` (pointer to type param) not supported in rXPP; `PtrResult`
  module helpers used instead.

Remaining: processing layer (name resolution, type check, extensions,
generics/monomorphization), interpreter in CLI (maybe a `-g` interpreter or
`--run` route), self-host M6, more AetherC features (generics, extensions,
arrays, function pointers), tests for those.

## Update — implementation progress 2 (2026-12-19, later)

- `@static_include` works in Catpp CLI + AetherC: included files load as
  their own modules (stem::*), relative path join/normalise, duplicates and
  cycles skipped, missing include = E3003; dumps list every file; AetherC
  generates one C file for all units (`aetherc::generate_units`).
- Parser accepts generic enum struct variant paths (`Result<A, B>::Error { }`)
  and `include/libAether.xpp` now parses with 0 diagnostics.
- Interpreter: arrays/pointer-count, `.data`/`.length`, pointer arithmetic,
  tuples, function pointers (&name, indirect calls, null call R1001),
  overload by arity, extensions (provide/define; no require validation).
- CLI `--interp` flag runs the AST interpreter for one or several files
  (`interp::run_units` merges units), forwards `--` args, prints runtime
  errors, returns main's exit code. `--interp` with `-g` is a usage error.
- Tests: 43 test folders; `build/tester.exe build/catpp.exe tests` ->
  43 passed, 0 failed. `interp_selftest.xpp`: 28 checks. `frontend_selftest`:
  all passed (includes libAether.xpp parse check).
- Still open: processing layer (name resolution, type check, extension
  validation, generics/monomorphization); AetherC support for generics,
  extensions, arrays, tuples, function pointers; module privacy enforcement;
  `--explain E3003`; self-host M6. AetherC cannot yet generate C for
  `include/libAether.xpp`.

## Update — implementation progress 3 (2026-12-19, later)

- AetherC now supports @c_include path resolution, arrays/tuples, function
  pointers, extensions (require/provide/define + extend method injection)
  and generics (monomorphized functions/structs/enum structs, sizeof/alignof
  and casts through type parameters, unqualified type args from callers).
  `include/libAether.xpp` compiles to C and runs (Arena, Vec, print).
- Interpreter: type-based overload selection, extension `require` validation
  (R1007). `--explain E3003` added.
- Self-host (M6) works: `bash selfhost.sh` builds stage 1 with rXPP, stage 1
  compiles `code/v0/main.xpp` with `-g AetherC`, gcc builds stage 2, stage 2
  passes all 56 tests, and stage 2 vs stage 3 generated C is identical.
- Tests: 56 folders, all pass with `build/tester.exe build/catpp.exe tests`
  and with the self-hosted stage 2. `interp_selftest`: 31 checks.

Remaining (M7 and polish):
- Separate processing layer (name resolution, type check, extension
  validation, monomorphization before generation) is still inside the
  generators/interpreter, not a shared pass.
- Module `pub` privacy is not enforced; extension `require` checks are by
  name/arity only.
- Interpreter lacks generics and integer-width overload distinctions.
- AetherC: no value-generic const-if folding, no generic extension on
  generic targets, no ambiguity diagnostics.
- M7: comptime via the interpreter, emit/macros, typeof, AetherLLVM (needs
  IR), compiler-backed tooling.

## Update — implementation progress 4 (processing pass and roadmap items)

- `code/v0/compiler/process.xpp` (module `process`): shared processing pass
  run by the CLI after parsing/loading all units. Builds `Program` (symbols
  across units with qualified names, pub flags, node ids, unit ids),
  resolves names, enforces module `pub` privacy (E3002), reports unknown
  names (E3001), validates extensions (E4002: unknown target/extension,
  missing require by name+arity, define collision, duplicate method,
  two provides). AST records `pub` via a flag (not printed in dumps).
  Fixed multi-unit bug: extend validation now checks only the walked unit
  (node ids are per unit).
- Interpreter: lazy monomorphization for generic functions, methods, structs
  and enum structs (type args and value params); integer-width tracking with
  width-aware overload scoring and ambiguity R1007.
- AetherC: value-generic `if` folding (incl. recursive `fact<N>`), extension
  methods on generic targets, comptime-kind/arity overload selection with
  E5001 no-match/ambiguous diagnostics; identical duplicate extern("C")
  declarations no longer count as ambiguous; `let` type inference fix in
  source (explicit bool types).
- Tests: 72 folders pass; selfhost.sh green (stage2 == stage3).
- Not yet: AetherC and the interpreter still have their own monomorphization
  and resolution; they do not consume `Program` yet (next step: move
  monomorphization/typed result into process and make both consume it).
  Struct field/method privacy and `using` are not checked.
- Still open: M7 (comptime through interpreter, emit/macros, typeof,
  AetherLLVM typed IR, compiler-backed tooling).

## Update — implementation progress 5 (shared Program, privacy, git)

- Interpreter switched to shared `process::Program`: tables built from Program;
  own decl scans and lazy monomorphization deleted; `using ns;` for calls;
  generic extension methods and extension methods on generic targets work.
  `process.xpp` exposes shared `mono_*` helpers.
- AetherC consumes `Program` for symbols and qualified-name lookup
  (collect_from_program; old collect_decls deleted). Generic instantiation is
  STILL the generator's own emission-time substitution stack (open item).
- Member privacy: non-pub struct fields/methods used from another module give
  E3002 (pub per member and public:/private: sections both work; parser sticky
  section fix). Shared structs and libAether got `public:` sections.
- Repo is now a git repository; commit per turn.
- Checks: build.sh pass, 81 tests pass, selfhost.sh identical.
- Last verified before git init (no changes pending).

## Update — implementation progress 6 (shared mono growth, git)

- process.xpp shared monomorphization now substitutes value parameters
  (`<N: u32>` etc.), folds constant expressions over value params and folds
  constant `if` into the selected block (recursive `fact<N>`), and qualifies
  type arguments in the caller's scope (`mono_qualify_arg`).
- Tests `vg_shared_cc` (-g AetherC --run) and `vg_shared_interp` (--interp)
  prove value-generic recursion fact<5> = 120 through both paths.
- Still open: AetherC's generic instantiation is still its own emission-time
  substitution stack; the switch to process::mono_* cloned nodes, deletion
  of that stack, and extension-binding injection for generic instances in
  process.xpp are not done.
- Git: repo initialized, first and second commits made (one per turn).
- Checks: build.sh pass, 83 tests pass, selfhost.sh identical.

## Update — implementation progress 7 (AetherC on shared monomorphization)

- process.xpp shared mono: value-param substitution, constant folding and
  constant-if folding in clones, caller-scope type arg qualification, switch
  label text substitution (generic variant labels), struct generic parameter
  parsing from text2 (structs and enum structs), and extension-binding
  injection for generic instances (`ExtBind` table filled by analyze,
  `mono_instance_struct` clones bound provide/define methods into the
  instance, `mono_ext_method_count`/`mono_ext_binding_qname` queries).
- AetherC: deleted the substitution stack (subst_find/subst_push/subst_text/
  push_sym_substs, Sym.gtempl/gargs, apply_ext_bindings/record_ext_binding).
  Generic instances are now process::mono_fn / mono_instance_struct clones
  emitted as ordinary declarations; instance dedupe table in the generator;
  extension methods on generic targets come from the shared clone.
- Tests: 87 folders pass; gen_selftest ok (23 samples, gcc compiles them);
  selfhost stage2 == stage3. Added gen_u_shared_* tests (generic from an
  included file and generic extension method, AetherC vs --interp same exit).

## Update — implementation progress 7 (M7 step 1: comptime and exec)

- `comptime` globals and functions: parser sets AST flag bit 2; `interp::comptime_pass`
  runs after `process::analyze`, evaluates comptime globals in order and folds
  comptime calls with constant arguments via the interpreter core; values stored
  on nodes (flag 4). AetherC emits literals and skips comptime functions; the
  interpreter reads the same values. New code E4004 (comptime error) with
  --explain text: non-constant arguments, writes to comptime globals, failed
  evaluation. Values supported: integer, bool, char.
- `exec(input)` builtin (interpreted and comptime code): accepts source text
  (c8* / string), a token list from `host_lex(source)`, or an AST node from
  `host_parse(source)`. Returns `ExecResult { public: bool ok; i64 value;
  u32 code; c8* message; public: }`. Runs in the same interpreter state and scope
  stack (sees and changes caller locals/globals and active `using` prefixes); no
  restart. Runtime errors inside exec are captured (ok=false, code, message) and
  the caller keeps running. No `;` in snippet = expression; `;` = statement list.
- Tests: ct_comptime_c, ct_comptime_i (52); ct_comptime_exec_c, ct_comptime_exec_i
  (42); ct_exec_text (11), ct_exec_tokens (12), ct_exec_node (13),
  ct_exec_using (14); ct_err_comptime_arg, ct_err_comptime_assign (E4004, exit 1);
  ct_explain_e4004; ct_gen_c (C golden). interp_selftest now 43 checks.
- Checks: build.sh pass, 99 tests pass, interp_selftest 43 pass, selfhost 99 pass
  and stage2==stage3, gen_selftest ok.
- Demo rule: 0 of 21 rXPP demos compile and match under catpp at this point
  (see demo-inventory.md; non-comptime gaps are owned by the parallel chat).

## Update — implementation progress 8 (M7 step 2: typeof, comptime values, emit, agent view)

- `typeof(expr)` / `typeof(type)` (rXPP has no typeof; this is the chosen small
  form): compile-time type value in type positions (declarations, casts, generic
  type arguments, `sizeof`/`alignof`, comptime code). New `process::resolve_typeof`
  pass rewrites `typeof(...)` texts after analyze. Infers identifiers
  (locals/params/globals), literals, casts, calls to known functions, unary and
  binary expressions, known struct fields. Unresolved gives E4004. Limits: no
  nested typeof in a cast/call return type, no `this`, no index expressions.
- Comptime values: float and string now work in comptime pass, folding,
  interpreter and AetherC (`AstNode.fvalue`/`svalue`, flags bits 8 and 16; C
  literal helpers). Fixed-size arrays as comptime values are not supported.
- `emit` / macros: in a comptime function, scoped `emit { ... };` parses its
  raw inner source through the normal parser and processing pass. In statement,
  declaration or member position it splices statements or members at the call
  site; in expression position it replaces the call with the parsed expression.
  Macro parameters are replaced by the actual argument text; caller locals are
  visible. String call forms `emit("...")` and `emit_expr(...)` are removed
  and report E4017. Implemented in the shared comptime pass, so the interpreter
  and AetherC agree. Errors in emitted text carry the emit call-site span
  (parse errors E4004; semantic errors use the normal code).
- Error views: `diag::diag_render_agent` gives `--dFormat=agent` JSON Lines
  (`code`, `severity`, `file`, `line`, `col`, `start`, `end`, `message`, `hint`)
  for compile, generator and interpreter runtime errors. `ExecResult.code` uses
  the normal runtime error number (for example 10002 for R1002).
- Bug fixed (lead): string literals containing `typeof(` crashed `tf_resolve`
  (unsigned length underflow). `tf_resolve` now bounds the inner text, and
  `tf_walk` skips StringLit/CharLit nodes. Regression tests ct_typeof_strlit_c/_i.
- Tests added: ct_typeof_c/_i, ct_comptime_float_c/_i, ct_comptime_string_c/_i,
  emit_stmts_c/_i, emit_expr_c/_i, emit_loop_c/_i, emit_err_span,
  emit_err_span_agent, ct_agent_e4004, ct_agent_runtime, ct_exec_code,
  ct_typeof_strlit_c/_i; interp_selftest now 48 checks.
- Checks: build.sh pass, 118 tests pass, interp_selftest 48 checks exit 0,
  gen_selftest ok, selfhost green with identical stage 2/3 C.

## Update — implementation progress 9 (comptime layers, side effects, struct values, local comptime)

- `comptime(N)` layers: parser stores layer N in AST flags bits 24..31 (as N+1).
  Higher layer N runs first (layer 1 before layer 0), source order within a
  layer. Comptime globals and comptime calls both run in layer order. A
  declaration or comptime function at layer N that reads a comptime global of a
  LOWER layer (which runs later) gives E4004: "comptime declaration/function at
  layer N reads `X` from later layer M", with the span.
- Void comptime functions with side effects: while the interpreter core runs
  the comptime pass (`Interp.ct_mode`), a call to extern `printf` prints
  `[comptime] <formatted text>` + newline to compiler stdout (compile phase,
  before runtime output). The interpreter flushes stdout before spawning the
  runtime binary. Void comptime calls are marked with AST flag 64: AetherC
  emits `((void)0)`, the interpreter returns void.
- Struct-typed comptime values: when a comptime call returns a struct value, the
  comptime pass serializes it as `Point { .x = 5, .y = 10 }`, parses it through
  the shared parser and replaces the call node with that StructInit expression,
  so AetherC and the interpreter handle it as normal code.
- Local comptime declarations: `comptime Type name = expr;` sets flag 2 on the
  Let node; the comptime pass evaluates it after call folding, stores the folded
  value on the node (flag 4/8/16), AetherC emits the literal and the interpreter
  reads the folded value. Writes to a local comptime declaration give E4004
  "cannot assign to comptime local `name`".
- `include/csupport.h` (lead): `catpp_spawn` now prefixes a bare executable name
  with `.\` on Windows and flushes stdout/stderr before spawning, so
  `-g AetherC --run` works for files in the current directory and compile-phase
  `[comptime]` lines come before runtime output.
- Tests added: ct_layer_demo5_c/_i, ct_layer_demo8_c/_i, ct_layer_order_fail,
  ct_layer_order_agent, ct_printf_c/_i, ct_struct_c/_i, ct_local_c/_i,
  ct_local_assign_fail; interp_selftest checks 49-53 (53 total).
- rXPP demo5 and demo8 now match rXPP output, line order and exit code 0 on both
  backends (AetherC via gcc and the interpreter).
- Checks: build.sh pass, 131 tests pass, interp_selftest 53 checks exit 0,
  gen_selftest ok, selfhost green with identical stage 2/3 C.
- Demo count: 2 of 21 match (demo5, demo8); other demos still fail for the
  non-comptime gaps owned by the parallel chat.

## Update — implementation progress 10 (merge demo-gaps)

- Merged branch `demo-gaps` from E:/Dev/Catpp-demos (commits c5dd472..b10eec5) into
  main. Conflicts were only in parser.xpp: kept `typeof(...)` type scanning and
  the worker's mixed path/generic segment loop; `foreach` now uses
  `parse_foreach` and local `comptime`/`lax` prefixes still set flag 2.
- Bare `comptime` items are layer 1 (rXPP rule); `comptime(N)` uses N; layer
  order is descending (higher layer first). plain != 0 layer.
- `catpp_spawn` on Windows wraps commands in an extra quote pair for `cmd /c`
  with and without args, flushes stdout/stderr before spawn, and prefixes a
  bare executable name with `.\`. Fixed `'\0'` to `'\0'` (multi-char warning).
- `ct_is_const` treats a type conversion call such as `u32(1)` as a constant
  when its argument is constant.
- Tests: 135 pass (131 + run_member_ptr, run_generic_overload, run_calculator,
  run_calculator_err). tests/demos.sh: 13 passed of 20 required demos.
- Remaining demo failures: demo7 (comptime { ... } block parse), demo11 (gcc:
  demo11__twice undeclared in pick_unary), demo14 (unknown type in AetherC at
  Counter(T start) constructor), demo15 (float generic arg `half_f64<5.0>()`
  parse), demo18 (let at file scope unknown type in AetherC), demo19 (comptime
  struct global / reference params unsupported), demo21 (comptime overloaded
  generic function `ck<u32>` evaluation fails), demo6 fails in rXPP itself.

## Update — implementation progress 11 (comptime demo gaps: demo18/19/21)

- Value/reference generic parameters are now substituted as parsed AST
  expressions in `process::mono_clone` (new `mono_splice_expr` /
  `mono_append_subtree`; `MonoSubst.is_value`). Arguments like `u32(4)`,
  `u32(u8(3))`, `u32(-1)`, `f64(1)`, `origin.x` and `Color::Red` become real
  nodes in both backends instead of raw identifier text.
- Generic overload selection now matches type-argument kind (type vs value):
  interpreter `find_generic_free_best`/`find_generic_method_best` take the
  type-argument texts and check `fn_generic_kinds_ok`; AetherC uses
  `targ_is_value_g`. Runtime, comptime and AetherC agree (demo21 `ck<u32>` vs
  `ck<7>`; choose_kind/arity/exact/mix/ext still pass).
- Comptime struct globals (demo19 `comptime Vec2 origin = ...`) are bound in
  the comptime scope and rebuilt from their initializer by both backends.
  Comptime reference parameters (`bump<counter>()`, `read<counter>()`) bind by
  substitution and update the comptime global. Generic comptime calls in
  normal code (`ct_process_call`) now resolve type/value arguments too.
- tests: ct_demo19_c/_i, ct_demo21_c/_i; interp_selftest checks 54-56 (56 total).
- `const` reference writes are not diagnosed yet (substitution loses constness).
- Interpreter additions for demo19/demo21 --interp parity: struct constructor
  calls (`Holder(x, 7)`, `field(value)` initializers), reference fields as
  cell pointers (member_cell dereferences them), generic parameter type
  substitution in overload scoring (`exact<u32>(u32(5))`), member function
  pointers (`&Type::method<T>`, `&obj.method<T>`, `m->(...)`, bound calls) with
  expected-signature overload selection from the `method ...` local type.
- Checks (helper): build.sh pass; tester 139 pass; interp_selftest 56 checks;
  tests/demos.sh demo19 demo21 both PASS (--interp also exit 0, no output).

## Update — implementation progress 11 (comptime demos 18, 19, 21)

- demo19: comptime struct globals (`comptime Vec2 origin = Vec2 { ... }`, fields as
  generic value args), comptime reference params (`bump<counter>()`,
  `read<counter>()`, mutation persists to the comptime global), generic value args
  as real expression ASTs (`u32(4)`, `u32(u8(3))`, `u32(-1)`, `f64(1)`,
  `origin.x`, `Color::Red`) via `mono_splice_expr` in `mono_clone`, and struct
  constructors with reference fields in the interpreter.
- demo21: comptime overload selection for generic comptime functions by
  type-argument kind (type vs value): `ck<u32>(u32(1))` = 11, `ck<7>(u32(1))` = 12;
  interpreter generic scoring substitutes type parameters; member function
  pointers with expected-signature selection; `ct_is_const` accepts constant
  type conversions. Tests ct_demo19_c/_i, ct_demo21_c/_i; selftest checks 54-56.
- demo18: file-scope `let` type inference (`process::resolve_let_globals`,
  smallest unsigned/signed type from the initializer like rXPP); globals are
  initialized in dependency order (`process::global_init_order`, includes
  globals read through called functions) in both the interpreter
  (`init_globals_prog`) and AetherC (`__catpp_init_globals`). Tests
  ct_demo18_c/_i (exit 350 like rXPP --run) and ct_let_global_c/_i.
- Checks: build pass; 143 tests pass; interp_selftest 56 checks exit 0;
  gen_selftest ok; selfhost green with identical stage 2/3 C; demos.sh: 16 passed of 20
  required demos (16 of 21 total; demo6 fails in rXPP itself). Remaining:
  demo7, demo11, demo14, demo15 (owned by the parallel demo worker).

## Update — implementation progress 12 (demo11, demo14, demo15, demo7; all demos pass)

- demo11 (896d14c): emit comptime functions whose address is taken.
- demo14 (1a9b8d9): generic class constructors and nested generic struct defs.
- demo15 (8e9ae81): comptime value arguments (floats, strings, structs, null,
  comptime call) and generic member pointers.
- demo7 (cd21737): parse a structural aggregate return type
  (`comptime { Fields } name(...)` makes a struct `__ct_agg_<name>`), turn an
  array literal returned from a comptime call into a pointer/count struct
  value, print array comptime values as `[a, b, c]`, keep a `lax comptime`
  call with an unknown argument as a runtime call, do not skip a `lax`
  function in AetherC (bit 32 in source means lax), lower an array literal in
  a struct initializer for a pointer field, and print `%zu` in the
  interpreter. Tests demo7_c and demo7_i.
- `12-comptime-runtime-calls.md` records the rule for a runtime function
  called from a comptime function body. Tests ct_runtime_callee_c/_i prove
  that the body call runs at compile time in the interpreter.
- Checks: build pass; tester 153 passed, 0 failed; `tests/demos.sh`: 20
  passed of 20 required (21 total; demo6 fails in rXPP itself); selfhost green
  with identical stage 2/3 C.

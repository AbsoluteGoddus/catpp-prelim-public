# 08 — Milestones and build order

Status: `[proposed]`. We build only after the plan is settled.

Note: rXPP is retired and is no longer part of the build or tests. The
build uses the stored Catpp binary in `../catpp_binaries` and Catpp builds
itself. Older rXPP steps below are historical.

## Principle

Build a vertical slice. Each milestone ends with something that runs and is
checked. Do not build the whole compiler before the first test passes.

## Milestones

**M0 — rXPP gaps probe**
- Write probe programs for file I/O, `malloc`, strings, arrays, `sizeof`,
  extensions, generics, modules, opaque C pointers, `@static_include`,
  `argc`/`argv`, variadic functions and print routing.
- Record failures in `10-rxpp-gaps.md`.
- Fix only the gaps Catpp v0 needs in rXPP (in the rXPP repo). This may
  include `sizeof`/`alignof` builtins (see `06-language-v0.md`).
- Done already (2026-12-19): module rules in rXPP (implicit file module,
  `@static_root`, nested modules, included-file modules); `code/tour.xpp`
  uses every rXPP feature; `11-formats.md` has the dump format plan.

**M1 — project skeleton and allocator**
- Create `code/v0/main.xpp` (root for the Catpp build, `@static_include` of the
  rest) and `include/` (`libAether`) with `module` blocks.
- `libAether::v0::alloc`: `Allocator` and `RetryingAllocator` extensions,
  `Arena`, `Result<T, E>` and `AllocatorError`, `reset`.
- `libAether::v0::io` and `libAether::v0::print`: read file, write file,
  stdout/stderr, the routed `print`.
- Build with the stored Catpp binary and run a small self-test.
- Create `tests/tester.xpp` (small X++ test runner built with Catpp).

**M2 — shared frontend**
- SourceManager, diagnostics with spans, lexer with full token array.
- `--dToken` dump.
- Test: lex all stored `demo*.xpp` without crashes.

**M3 — parser and AST**
- AST nodes with ids and spans. Parser for the v0 subset with error recovery,
  including modules.
- `--dAST` dump.
- Test: parse the stored demos in the v0 subset; parse Catpp's own files once
  they exist.

**M4 — processing and AetherC**
- Name resolution (module rules from `06-language-v0.md`), type check,
  extension validation.
- `AetherC` generator (`-g AetherC`), detached from compiler and interpreter,
  acting only on the AST.
- Test: compile and run selected demos (`demo4`..`demo10`, `demo20` subset)
  and compare program output with expected outputs.

**M5 — interpreter**
- Runtime values, call stack, program allocator. Executes the **AST** first.
- Used by the CLI run path and later by comptime.
- Test: run the same small programs through the interpreter and `AetherC`;
  outputs match.

**M5b — typed IR (later, not v0)**
- Define and build the typed IR only when needed (optimizations, `AetherLLVM`,
  or faster interpreter). Until then, interpreter executes the AST and
  `AetherC` generates from the AST. See `02-pipeline.md`.

**M6 — self-host**
- Catpp compiles its own source with `-g AetherC`.
- Compare generated programs with expected outputs and stage outputs from
  Catpp itself: same token/AST dump and same compiled output for test programs.
- Fix differences until Catpp builds Catpp.

**M7 — Catpp-owned features**
- Comptime evaluation through the interpreter (replaces rXPP's C-run method).
- `emit` and token macros (with APEX integration later).
- `typeof`, further language features, extensions built with Catpp.
- `AetherLLVM` generator when the IR exists.
- Compiler-backed tooling (replace the heuristic LSP).

## Testing approach

- Each test has its own subfolder in `tests\` with an `.md` file that says
  what it checks and what it expects, plus input and expected files.
- Larger tests can be structural (multi-file, multi-stage).
- Golden tests: input `.xpp` plus expected tokens/AST/output.
- Compare Catpp's generated behavior with expected outputs on the shared subset.
- Interpreter vs `AetherC`: same program, same output.
- Self-host test: the stored Catpp binary builds stage 1; stage 1 builds stage 2;
  stage 2 builds stage 3; stage 2 and stage 3 should behave the same and produce
  identical C.

## Immediate next step after planning

Answer remaining questions in `09-open-questions.md`. Then start M0.

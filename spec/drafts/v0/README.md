# Catpp v0 design drafts

Status: draft, 2026-12-19
Project: Catpp, the X++ compiler and interpreter, written in X++.
Repository: `E:\Dev\Catpp\`
Bootstrap: Catpp builds itself with the stored Catpp binary in `../catpp_binaries`. rXPP is no longer part of the build or tests; older rXPP notes in these drafts are historical.

These files plan Catpp v0 only. Nothing here is final. Each decision is marked
`[agreed]` (chosen by the user), `[proposed]` (waiting for the user), or
`[open]` (not decided yet).

## Files

| File | Topic |
|---|---|
| `01-layout.md` | Repository layout, libraries, modules, compiler vs interpreter |
| `02-pipeline.md` | Shared frontend, compiler stages, interpreter, IR plan |
| `03-allocators.md` | Allocator extension, Arena for v0, rules for all code |
| `04-cli.md` | Command line, generators, output files, run mode |
| `05-errors.md` | Error format and Catpp's own error codes |
| `06-language-v0.md` | X++ subset Catpp v0 uses; historical bootstrap gaps |
| `07-macros-apex.md` | AST access for comptime macros and APEX |
| `08-milestones.md` | Build order, tests, self-hosting loop |
| `09-open-questions.md` | Question and answer record |
| `11-formats.md` | Token and AST dump formats (human and agent views) |
| `15-operator-overloading.md` | Operator overloading and literal suffix operators |
| `error-catalog.md` | Catpp error code ranges and catalog |
| `handoff-summary.md` | Handoff summary for a new chat |

## Fixed decisions

- `[agreed]` Allocators from the start. v0 defines one concrete allocator,
  `Arena`, behind a generic `Allocator` extension. All code takes an allocator.
- `[agreed]` Allocation failure uses a result type, a compiler error, and
  mitigation attempts (for example, several allocation tries).
- `[agreed]` Catpp has both a compiler and an interpreter. Both act on the AST
  at first: the interpreter executes it, the compiler generates or emits from
  it. The generator is fully detached from both and acts only on the AST.
- `[agreed]` Extensions are in the v0 language subset, in the form
  `extension Queue { ... }; extend CircularQueue by Queue;`.
- `[agreed]` `enum struct` is required in v0. `enum class` and `class` are
  not handled by v0. `struct` is.
- `[agreed]` Catpp is a separate project at `E:\Dev\Catpp\`. It does not mix
  files with rXPP.
- `[agreed]` Code is X++ modules. Catpp uses `module name { ... };` blocks.
  Modules are core to the language, not an afterthought.
- `[agreed]` The standard library is `libAether`, with modules under
  `libAether::v0::*`. The allocator lives in `libAether`.
- `[agreed]` The compiler is split into Lexing, Parsing, Processing and
  Generation. Compiler and interpreter share the shared parts.
- `[agreed]` CLI: `catpp <!file> [-g <!generator>] [-o <!output_file>]`.
  With no generator, Catpp dumps tokens and/or AST to the output file.
  `--run` needs a generator; with no generator it is an error.
- `[agreed]` Generator names: `AetherC` for C output, `AetherLLVM` for LLVM IR.
- `[agreed]` Error format follows rXPP (`error[E####]` layout), but Catpp owns
  its own code table. Catpp is not bound to rXPP codes.
- `[agreed]` Parser keeps the full token array and source spans so AST-level
  macros (`emit`) are easy to add later.
- `[agreed]` Two separate things: what Catpp **can use** to build itself
  (everything rXPP offers, plus small rXPP tweaks as we use the language) and
  what Catpp **supports** as a compiler (the v0 subset).
- `[agreed]` `sizeof`/`alignof` are compiler builtins lowered per type, plus
  typed allocator helpers on top. Can change later.
- `[agreed]` Allocation returns `Result<T, E>` (`code/return.xpp`) with
  `AllocatorError`. Two contracts: `Allocator` (one attempt) and
  `RetryingAllocator` (retries; attempt count is the comptime global
  `ALLOC_RETRY_ATTEMPTS`). See `03-allocators.md`.
- `[agreed]` With `-g`, `--dAST`/`--dToken` dumps go to side files
  (`<stem>.ast.txt`, `<stem>.tokens.txt`). Runtime errors use `R1xxx`,
  warnings use `W1xxx`.
- `[agreed]` `enum struct` follows rXPP rules, plus a compile error for a
  non-exhaustive `switch`; `default:` is allowed.
- `[agreed]` `@static_include` is in v0, like `#include ""` in C++.
- `[agreed]` Catpp v0 code lives in `code/v0/` with `main.xpp` as root;
  `libAether` lives in `/include`; `tests/tester.xpp` runs the tests.
- `[agreed]` A file is an implicit module named by its stem; everything is
  inside a module; `@static_root: true` replaces the file root.
- `[agreed]` The interpreter can call C, like the v5 JS compiler. Print is
  `libAether::v0::print`, routed to the C backend. `argc`/`argv` are in v0.
- `[agreed]` No code yet. Plan first, then build.

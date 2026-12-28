# 01 — Repository and module layout

Status: `[agreed]` repository is at `E:\Dev\Catpp\`. Layout details below are
`[proposed]` unless marked.

## Top-level layout

```text
E:\Dev\Catpp\
  spec\                 design docs (this folder is spec\drafts\v0\)
  include\              libAether modules (the standard library itself)
  code\
    v0\                 Catpp v0 sources
      main.xpp          root file for the Catpp build (includes the rest)
      cli.xpp           command line, options, generator selection
      *_selftest.xpp    module self-test programs (frontend, generator, interpreter, m1)
      shared\           shared frontend and support types (lexer, parser, AST, diag,
                        source, text, token, typetext, apex_host, dump)
      compiler\         Catpp compiler processing (process.xpp)
      interpreter\      Catpp interpreter (interp.xpp)
      generators\       detached generators (aetherc.xpp, AetherLLVM later)
  tests\
    tester.xpp          small X++ test runner (compiled by Catpp)
    <test-name>\        one subfolder per test
      <name>.md         what the test checks and what it expects
      <name>.xpp        input source
      expected\         expected token/AST/output files
  demos\
    <name>.xpp          demo programs
    expected\           expected demo stdout and exit codes
```

`[agreed]` Catpp v0 code lives in `code/v0/`. `code/v0/main.xpp` is the root
file: it pulls in the other files with `@static_include`. A file can hold
several modules.

`[agreed]` Tests live in their own subfolder inside `tests/`, each with an
accompanying `.md` file that says what the test checks and what it expects.
Larger tests can be structural (multi-file, multi-stage).

`[agreed]` Tests are run by a small X++ test runner, `tests/tester.xpp`. It is
built by the cached Catpp compiler, then it runs the test folders and reports
pass/fail. rXPP is no longer part of the build or tests.

`[agreed]` `libAether` lives in `include/` for now, as X++ modules named
`libAether::v0::*`. The compiler finds `include/` as the standard library
search folder (next to the repository root or the executable; exact lookup
rule in `04-cli.md`).

## Separation rule

Four parts are clearly separate:

1. **Library** (`libAether`) — generic data types, allocators, strings,
   containers, file I/O helpers. No compiler types.
2. **Compiler** — source manager, lexer, parser, AST, processing (name
   resolution, types, extensions, comptime, lowering).
3. **Interpreter** — executes the AST and runs the program.
4. **Generators** — detached output backends. `AetherC` first, `AetherLLVM`
   later.

The compiler and interpreter must **not** duplicate shared work.
`[agreed]` shared parts:

- Source manager (files, spans, line/column lookup).
- Lexer and token definitions.
- AST node definitions.
- Parser.
- Diagnostics (error list, rendering).
- The allocator interface and Arena.
- Constant evaluation tables.

Put these in `shared\`. All other parts call them.

## Generator detachment

`[agreed]` Generators are fully detached from the compiler and interpreter.
A generator acts only on the AST (for now). It does not read compiler state,
does not run passes, does not call the interpreter, and does not call back
into the frontend. Input: AST (and a small output/allocator context). Output:
text or tokens for the target format.

That makes a backend replaceable: a new generator or a changing backend only
implements the generator interface against the AST.

`[agreed]` Generators use X++ extensions where applicable. Extensions give a
shared interface for backends that are still changing.

## Compiler split

`[agreed]` Catpp separates:

- **Lexing** — tokens.
- **Parsing** — tokens to AST.
- **Processing** — name resolution, type check, extension validation,
  comptime (through the interpreter), monomorphization, lowerings.
- **Generation** — separate, detached generators selected by `-g`.

Processing is its own layer. Passes act on the AST (or later IR), not on C
text.

## Interpreter split

`[agreed]`:

- Uses the shared lexer/parser/AST.
- Executes the AST first (see `02-pipeline.md`).
- Owns a **runtime**: values, environments, call stack, heap, allocator.
- Reports runtime errors with the same span format as compile errors, with
  their own code range (see `05-errors.md`).

## Modules

`[agreed]` Catpp source files use X++ `module name { ... };` blocks. Modules
are part of the heart of the language. Catpp v0 uses them for its own files
and must support them as a compiler.

Current `libAether` v0 modules (in `include/libAether/v0/`; `diag` lives in
`code/v0/shared/diag.xpp`):

| Module | Content |
|---|---|
| `libAether::v0::alloc` | `Allocator` extension, `Arena`, result type, allocator helpers |
| `libAether::v0::mem` | raw byte/pointer helpers, copy, zero |
| `libAether::v0::str` | `c8*`/length string views and helpers |
| `libAether::v0::io` | file read/write, stdout/stderr wrappers over C stdio |
| `libAether::v0::print` | `print(c8* fmt, ...)` router: the interface calls the backend behind it (see `02-pipeline.md`) |
| `libAether::v0::vec` | growable array helpers (`push_array`, `reserve`) |
| `libAether::v0::apex` | APEX parser, program, matcher and dump in `include/libAether/apex/` |

APEX lives in `include/apex/` and is loaded through `include/apex.xpp`.
`include/libAether/` has explicit roots `v0.xpp`, `TL.xpp` and `async.xpp`.

Compiler and interpreter code imports from `libAether::v0::*`. They must not
call C `malloc` directly. All allocation goes through an `Allocator`.

## Dependencies

```text
libAether  (no Catpp dependencies)
   ^
shared     (may use libAether)
   ^
compiler, interpreter, generators  (use shared + libAether)
   ^
cli        (uses compiler, interpreter, generators)
```

Generators must not depend on `compiler` or `interpreter`.

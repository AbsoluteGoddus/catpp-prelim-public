# 02 — Pipeline: frontend, compiler, interpreter, IR

Status: `[proposed]` unless marked.

## Shared pipeline

```text
source files
   |  SourceManager (load, spans, line/column)
   v
tokens (Lexer)            <-- shared by compiler and interpreter
   |  Parser (error recovery)
   v
AST (with spans, node ids) <-- shared
   |
   +--> Processing (compiler) --> AST with types/resolution
   |        |
   |        +--> Generator (detached, AST only) --> output file
   |
   +--> Interpreter (executes the AST) --> result / --run
```

The interpreter shares lexing and parsing with the compiler. No second parser.

## Compiler stages

1. **Lexing** — tokens with kind, source span, literal value, leading
   comments/docs. Tokens stay in an array (needed for later macros).
2. **Parsing** — AST. The parser recovers at `;` and `}`. It records an error
   node instead of stopping, so the compiler can report several errors.
3. **Processing** (separate from parsing and generation):
   - name resolution and scopes;
   - module loading;
   - type checking and conversions (same rules as X++ spec §3.8);
   - extension validation and method injection;
   - comptime evaluation (through the interpreter, not by running C);
   - monomorphization of generics;
   - later: lowering to IR and IR passes.
4. **Generation** — separate, detached generator selected by `-g`:
   - `AetherC` — C output;
   - `AetherLLVM` — LLVM IR output (later);
   - future generators.

Each stage only reads its input form and writes its output form. Processing
does not write C text. A generator acts only on the AST (for now). It does not
use compiler or interpreter state.

## Interpreter

`[agreed]` The interpreter executes the AST first. It is used for:

- `--run` with a generator output (see `04-cli.md`);
- later: `comptime` evaluation inside the compiler.

The interpreter API is a library call, for example:
`interp.run(unit, entry, argv, allocator) -> Result<Value, RuntimeError>`.

The compiler will call this API when it must evaluate comptime code. The CLI
calls it for run mode when that is enabled. No C compiler is spawned for
comptime. This removes the "transpile, compile, run, serialize" cycle that
rXPP uses.

Design points:

- Value model: tagged values for ints/floats/bool/pointers/strings/structs.
- Memory: allocations from an `Allocator` passed in by the caller. Program
  allocations go to a program allocator. No host heap leak across runs.
- **The interpreter can call C.** `[agreed]` It works like the v5 JS compiler:
  the interpreter has a hook for C functions, and a call from interpreted code
  to a C function goes through that hook. Details of the v5 method are still
  to be checked before M5.
- Errors: `RuntimeError` with code, message, span, call stack.

## C router and print

`[agreed]` C calls are routed. The program code does not know which side
prints or calls C; a small router decides:

- Under `AetherC`, the router lowers to plain C (a call, `printf`).
- Under the interpreter, the router lowers to the interpreter's C-call hook.

`libAether::v0::print` is the agreed print interface for v0:

```xpp
// libAether::v0::print
void print(c8* fmt, ...);
```

For now `print` internally calls the C backend (variadic C `printf`), through
the router. Programs must use `print`, not direct `printf` calls, so a later
backend can change the print path in one place. `print` follows the C
`printf` format rules for now (`[proposed]`).

## argv/argc

`[agreed]` `argc` and `argv` are in v0. The entry point receives them, for
example `i32 main(i32 argc, c8** argv)`. In run mode the CLI passes its own
arguments after the `--` separator (`catpp file.xpp -g AetherC --run -- a b`).
With `AetherC`, the generated C `main` forwards them; the interpreter builds
the same strings. Exact form is `[open]` in `09-open-questions.md`.

## Intermediate representation

`[agreed]` X++ will later have an IR, similar to Rust MIR and Zig AIR.
The typed IR is deferred to later. v0 keeps the architecture open for it.

### When Rust and Zig added theirs

- **Rust:** MIR was proposed in RFC 1211 (start date 2015-07-14), introduced
  in 2016, and turned on by default in Rust 1.12 (2016-09-29). That was about
  five years after Rust development started (2010) and about a year after
  Rust 1.0. Before MIR, the compiler lowered the full AST directly to LLVM IR.
  Sources: https://rust-lang.github.io/rfcs/1211-mir.html ,
  https://blog.rust-lang.org/2016/04/19/MIR ,
  https://blog.rust-lang.org/2016/09/29/Rust-1.12.html
- **Zig:** Zig used a basic-block IR in its early stage-1 compiler from around
  2017 (for example the December 2017 IR pass notes). The separate untyped
  **ZIR** and typed **AIR** split was documented by the 0.8.0 release (2021),
  when ZIR and AIR were described as the compiler pipeline. Before that, the
  compiler already used IR passes, but the ZIR/AIR split came later. Sources:
  https://andrewkelley.me/post/zig-december-2017-in-review.html ,
  https://ziglang.org/download/0.8.0/release-notes.html

Lesson: both languages started with a direct path (AST to backend) and added a
real IR when fresh designs were needed (borrow checks and optimizations in
Rust; comptime and multiple backends in Zig). Catpp defines the IR shape now
but builds it later.

### Proposed IR shape for X++ (later)

- **Typed IR**, per function, in a control-flow graph (basic blocks, like MIR).
- Instructions are simple: constants, arithmetic, load/store, branch, call,
  return, aggregate ops, casts.
- All types are resolved; no generics. Monomorphization and comptime run before
  IR lowering.

### What "M5" means for the IR

`[agreed]` The IR is deferred. In `08-milestones.md`, M5 is the interpreter
milestone. The IR work is a **separate later milestone after M5** (named
M5b in the milestone file): define and build the typed IR after the interpreter
works on the AST, and only when it is needed (optimizations, LLVM backend, or
faster interpreter). Until then:
- the interpreter executes the AST;
- `AetherC` generates from the AST;
- no IR exists in v0.

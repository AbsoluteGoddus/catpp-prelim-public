# 09 — Questions and answers

Status: all 7 big questions are answered. The rules are recorded in the
named files. Small open points that remain during the build are listed at the
end.

## Answered

1. **Allocator result type** → see `code/return.xpp` and `03-allocators.md`.
   Use `Result<T: type, E: type>` with `Success { T val; }` and
   `Error { E err; }`, and `enum struct AllocatorError` (starts with
   `OutOfMemory { };`). `alloc` returns `Result<u8*, AllocatorError>`.
2. **Mitigation** → two separate contracts (`03-allocators.md`).
   `Allocator` holds the basic allocation methods (one attempt). A second
   contract, `RetryingAllocator`, requires the same methods and adds the
   retrying methods. The attempt count is a comptime global,
   `ALLOC_RETRY_ATTEMPTS`, for now.
3. **Dumps when `-g` is given** → option B: side files
   (`<stem>.tokens.txt`, `<stem>.ast.txt`) (`04-cli.md`).
4. **Runtime and warning ranges** → option A: `R1xxx` runtime errors,
   `W1xxx` warnings (`05-errors.md`, `error-catalog.md`).
5. **`enum struct` rules for v0** → option B: rXPP rules plus a compile
   error for a non-exhaustive `switch`; `default:` is allowed
   (`06-language-v0.md`).
6. **`@static_include`** → option B: allowed. It is a core part of the
   language, used like `#include ""` in C++, so the compiler can be a
   collection of multiple files. Later, `builder.xpp` generates a list for
   `@include` (`06-language-v0.md`).
7. **`Allocator` sections** → option A with the draft names:
   `require`: `alloc`, `resize`, `free`; `provide`: `reset`;
   `define`: typed helpers (`alloc_type<T>`) (`03-allocators.md`).

## Answered, second set (2026-12-19)

1. **Build root and files:** `code/v0/main.xpp` is the root file; a file can
   hold several modules. Catpp v0 code lives in `code/v0/*`; `libAether`
   lives in `/include` for now (`01-layout.md`).
2. **C output:** like X++ now: one `.c` file, `gcc` default, `CC` selects
   another C compiler (`04-cli.md`).
3. **Interpreter and C:** the interpreter can call C. It works like the v5 JS
   compiler. C calls go through a router (`02-pipeline.md`).
4. **Dump formats:** planned in `11-formats.md`, with an experiment with
   granite4.1:3b and granite4.1:8b. Two views: human and agent.
5. **`argc`/`argv`:** in v0. **Print:** `libAether::v0::print(c8* fmt, ...)`,
   routed to the C backend for now.
6. **X++ rules:** keep rXPP rules. The large `code/tour.xpp` uses every rXPP
   feature.
7. **Modules:** a file is an implicit module named by its stem; everything is
   inside a module; `stem::*` paths; `@static_root: true` replaces the root
   module, once per file; modules nest. rXPP now enforces this (edited
   2026-12-19). Rules in `06-language-v0.md`.
8. **Tests:** a small X++ test runner at `tests/tester.xpp`.

## New open questions (second set)

1. **Dump view flag** (`11-formats.md`): `--dFormat=human|agent` (proposal),
   `--dAST=agent`, or separate side files for the agent view? The defaults
   follow the experiment: human tree for `--dAST`, aligned columns for
   `--dToken`; JSON Lines for agent AST, TSV for agent tokens.
2. **`main` spelling:** is `i32 main(i32 argc, c8** argv)` right? Is `argv`
   null-terminated and does `argv[0]` hold the program name? Are the run
   arguments after `--`?
3. **v5 JS compiler:** which parts of its interpreter and C-call method do we
   copy? A path to v5 or its notes will help before M5.
4. **C router shape:** a runtime table of function pointers passed in the
   context, or one function resolved at compile time per backend? (Proposal:
   compile time per backend now, a table later if a runtime switch is
   needed.)
5. **`print` format:** C `printf` rules (`%d`, `%s`, `c8*` strings) for now?
   (Proposal: yes.)
6. **rXPP module edge cases** (as implemented): `@static_root` on a nested
   module is rejected; an explicit top-level module with the same stem as an
   included file does not merge, only included files with the same stem
   merge; items outside a `@static_root` module stay in the implicit file
   module. OK?
7. **Stdlib lookup:** `/include` is searched plus `-I` folders and the root
   file folder (proposal in `04-cli.md`). OK?

## Still small and proposed (change any time)

- Alignment: explicit `align` parameter in raw `alloc`, inferred in typed
  helpers (`03-allocators.md`).
- Value of `ALLOC_RETRY_ATTEMPTS` (3) and Arena block growth (first block
  64 KiB, 2x) (`03-allocators.md`).
- Warnings on by default, no `-Werror` flag in v0 (`05-errors.md`).
- Error catalog codes: checked as each stage is added.

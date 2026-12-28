# 14 - Refactor plan: proper X++ compiler

Status: `[done]` (approved). Done: steps 1-35.
APEX is done. This refactor comes before any optimization or new feature.

Baseline: commit `514280f` (APEX A13). The suite has 349 tests: APEX A13 added
four tests to the 345 named in the request. Baseline results are 349 passed,
0 failed, 0 skipped; 20 passed, 20 required, of 20 demos; selfhost stage 2 and
stage 3 C identical.

## Rules for every step

- One step is one commit. Do not mix unrelated steps.
- Gate for every step:
  1. `rm -rf build && bash build.sh` succeeds.
  2. `./build/tester.exe ./build/catpp.exe tests` gives 349 passed, 0 failed,
     0 skipped.
  3. `bash tests/demos.sh` gives 20 passed, 20 required, of 20.
  4. `bash selfhost.sh` passes 349 tests and prints
     `selfhost: stage 2 and stage 3 C are identical`.
- Keep the test count at 349. Do not add test folders. Add new assertions to
  the existing self-test modules (`frontend_selftest`, `gen_selftest`,
  `interp_selftest`) or to existing tests.
- No behavior changes. Keep diagnostics, spans, dump bytes, generated C
  behavior and runtime results the same. Each step must pass the full gate.
- When a step changes `code/` or `include/`, update the bootstrap binary in
  `E:/Dev/catpp_binaries` after the Catpp commit, following the current store
  rule. Never push.
- Mark the step done in this note in the same commit, or in a small follow-up
  note commit if the step commit must stay code-only. Prefer the same commit.
- Code moves keep source comments and names unless the step is explicitly a
  cleanup step.

## Rules from the user for the D steps onward

- Catpp is an object-oriented language now, and its own code should read like
  one. Where a struct has behaviour, put that behaviour on the type as methods
  and call `list.push(x)` instead of `vec_push(a, &list, x)`. Keep the arena as
  an explicit parameter where allocation happens. Leave plain data structs as
  data. Do not churn code that is already clear.
- `Value` and the tag structs are a step on the way. After the refactor the
  user wants a dynamic `Var` type built with `operator.`, and APEX to return a
  HashMap of `Var`. Do not build the typed `Value` variants in a shape that
  blocks that.

## Scope of `@static_root`

Every module that is part of the library, compiler, interpreter, generator,
CLI, self-tests or test runner states `@static_root: true` explicitly. This
covers `include/**`, `code/v0/**` and `tests/tester.xpp`.

Files under `tests/<case>/` and `demos/` are input programs, not build modules.
They stay on the implicit file root. Wrapping them adds lines and bytes and
would change the spans that tests check. If the literal rule must cover those
input files too, add a separate mechanical pass after the compiler steps; do
not mix it with compiler behavior changes.

Every module file uses this shape (nested modules stay inside it):

```xpp
pub module libAether {
    @static_root: true;

    pub module v0 {
        pub module alloc {
            // module contents
        };
    };
};
```

For a compiler file such as `shared/text.xpp`, the wrapper is
`pub module text { @static_root: true; ... };`. File attributes such as
`@static_include` and `@c_include` stay at the top of the file, outside the
module body.

## Target file layout

```text
include/
  csupport.h
  libAether.xpp                      # umbrella only: @c_include + @static_include
                                      # list + explicit libAether root declaration
  libAether/
    v0/
      alloc.xpp                      # libAether::v0::alloc; ALLOC_RETRY_ATTEMPTS
      mem.xpp                        # libAether::v0::mem
      str.xpp                        # libAether::v0::str
      vec.xpp                        # libAether::v0::vec
      io.xpp                         # libAether::v0::io
      print.xpp                      # libAether::v0::print
    apex/
      core.xpp                       # tags, Span, ApexValue, ApexError
      program.xpp                    # ApexNodeKind, ApexNode, ApexDef, ApexPath, ApexProgram
      context.xpp                    # PredBinding, PrimBinding, ApexContext
      render.xpp                     # Buf, error views, program dump functions
      parser.xpp                     # Parse, parse_source, parse_pattern_source
      compile.xpp                    # finalize_source, compile_source
      matcher.xpp                    # Unit, Binding, MatchCtx, memo, continuations,
                                      #   match_node, CoreMatch, match_root
      match_api.xpp                  # SlotValue, MatchResult, match_path*, match_units*
    TL/                              # existing files; explicit roots stay
      circular_queue.xpp
      continuous_array.xpp
      linear_queue.xpp
      linked_list.xpp
      stack.xpp
    async/                           # existing files; explicit roots stay
      Atomic.xpp
      Mutex.xpp
      Os.xpp
      Thread.xpp

code/v0/
  main.xpp                           # includes; explicit root module main
  cli.xpp                            # explicit root module cli
  frontend_selftest.xpp              # explicit root module frontend_selftest
  gen_selftest.xpp                   # explicit root module gen_selftest
  interp_selftest.xpp                # explicit root module interp_selftest
  m1_selftest.xpp                    # explicit root module m1_selftest
  shared/
    text.xpp
    source.xpp
    diag.xpp
    token.xpp
    lexer.xpp
    ast.xpp
    apex_host.xpp
    parser.xpp
    dump.xpp
    typetext.xpp                     # NEW: shared APEX type-text parser and cache
  compiler/
    process.xpp
  generators/
    aetherc.xpp
  interpreter/
    interp.xpp

tests/
  tester.xpp                         # explicit root module tester
  <case>/...                         # fixture inputs unchanged

demos/
  ...                                # demo inputs unchanged
```

`include/libAether/apex.xpp` was removed in step 7. It was only a 178-byte
wrapper that included `../libAether.xpp`. The nine test inputs that included it switched to
`../../include/libAether.xpp` (the umbrella). `TL` and `async` files keep
their current include of `../../libAether.xpp`.

## Type-tag workarounds to replace

Replace a workaround only when the new form is clearer and the gate stays
green. Keep real enums (`TokenKind`, `NodeKind`, `ApexNodeKind`) and compact AST
payload fields where they are not overloaded tags.

| Workaround today | Where | Replacement |
|---|---|---|
| `ValueTag` enum plus one `Value` struct with `i`, `f`, `str/len`, `ptr`, `obj`, `type_id`, `handle` and 161 tag checks | `code/v0/interpreter/interp.xpp` | Proper `enum struct Value` variants with typed payloads and small constructor/accessor helpers; update in scalar and aggregate slices |
| `AstNode.flags` magic bits (pub, comptime, folded int/float/string, layer, generated, extern) | `shared/ast.xpp`, parser, process, interpreter, generator, dump | `NodeFlags` struct with named fields and helpers; remove raw bit masks |
| Folded values stored in `value`, `fvalue`, `svalue` and flag bits 4/8/16 | `shared/ast.xpp`, interpreter comptime pass, generator | `enum struct FoldedValue { None, Int(i64), Float(f64), Str(String::View) }` with set/get helpers |
| `ast::au_size`, `au_align`, `au_from_raw` and raw `arena_alloc_bytes(sizeof(Type)*n, alignof(Type))` casts | `shared/ast.xpp`, `cli.xpp`, `aetherc.xpp`, `interp.xpp` | `arena_alloc_type<T>` and generic allocation helpers; delete `au_*` after all callers move |
| 38 hand-written grow loops (`while next <= len ... copy ...`) | `text`, `token`, `ast`, `diag`, `source`, `apex_host`, `process`, `interp`, `aetherc`, `cli`, libraries | Generic `reserve`/`push` helpers in `libAether::v0::vec`; use `Vec<T>` where it does not change public data layout |
| `TypeEntry.kind` as `u8` magic values; `ProcSym.section`/`flags` magic values; `aetherc::Sym.flags` bit meanings | `interp.xpp`, `process.xpp`, `aetherc.xpp` | Real enums and flag structs/helpers for the disjoint fields; keep the indexed symbol table shape where passes need uniform lookup |

## Use of APEX, macros and comptime in the compiler

- **APEX**: Put the type-text pattern in `code/v0/shared/typetext.xpp`.
  Compile its program once per compilation and reuse it through the compiler
  context. First add a differential check in an existing self-test: old and
  new parsing of type texts agree on names, qualifiers, pointers, references,
  arrays, tuples, generic arguments and method types. Then replace duplicated
  hand-written type-text scanning in `process.xpp`, `interp.xpp` and
  `aetherc.xpp`, one consumer per step. Keep the hand-written error/recovery
  paths for source tokens; APEX handles text-to-type facts, not user
  diagnostics.
- **APEX in the parser**: after the type-text work, use cached token-unit APEX
  patterns for selected repeated recognizers in `parser.xpp` (attribute
  lists, `extern` headers and similar fixed shapes). Keep the existing error
  messages and recovery in hand-written code. Keep a pattern only if it
  removes boilerplate and all diagnostics stay byte-identical.
- **Macros**: use scoped `emit`/comptime macros to generate repeated code from
  one table: token kind words, node kind names and dump key fields, keyword
  and type-keyword lists, builtin type names and C maps, diagnostic code words
  and `--explain` descriptions. Generate repeated C emitter blocks in
  `aetherc.xpp` (field access, forwarding and constructor snippets) and
  repeated AST setup in `parser.xpp` where a macro makes the source shorter.
  Public function names and output strings stay unchanged.
- **Comptime**: use comptime globals/functions for constant lookup and mapping
  data (builtin type maps, node/token metadata, error text tables) where the
  current code is a long switch or repeated literal list. Check that the
  compiler still builds by Catpp from the stored bootstrap binary after each
  table move.
- **Templates**: use generic helpers for growable arrays, typed allocation and
  repeated value accessors. Do not introduce a generic container where a
  fixed struct is part of a public interface or where it changes output.

## Step order

Each step uses the full gate above, then commits.

### A. Split APEX out of `include/libAether.xpp`

1. Create `include/libAether/apex/core.xpp` and `apex/program.xpp` with explicit
   root modules. Move tags, `Span`, `ApexValue`, `ApexError`, `ApexNodeKind`,
   `node_kind_name`, `ApexNode`, `ApexDef`, `ApexPath`, `ApexProgram`, init/fail.
   Add the files to the `include/libAether.xpp` include list and remove the
   moved code. Gate, commit.
2. Create `apex/context.xpp` and `apex/render.xpp`. Move predicate/primitive
   bindings and context helpers, then `Buf`, error views and the A13 program dump
   functions. Gate, commit.
3. Create `apex/parser.xpp`. Move `Parse` and all parser functions
   (`parse_source`, `parse_pattern_source` and helpers). Gate, commit.
4. Create `apex/compile.xpp`. Move `finalize_source`, `compile_source` and
   their helpers. Gate, commit.
5. Create `apex/matcher.xpp`. Move `Binding`, `MatchOutcome`, `MemoEntry`,
   `Unit`, `MatchCtx`, default axiom matching, continuation engine, memo
   matching, `match_node`, `CoreMatch` and `match_root`. Gate, commit.
6. Create `apex/match_api.xpp`. Move `SlotValue`, `MatchResult`, and all
   `match_path*`/`match_units*` entry points. Gate, commit.
7. Remove `include/libAether/apex.xpp`. Update the nine test includes and
   `13-apex-plan.md` paths to the umbrella. Keep `TL`/`async` includes on the
   umbrella. Gate, commit.

### B. Split the rest of `libAether`

8. Create `include/libAether/v0/alloc.xpp` with explicit root module
   `libAether`, `ALLOC_RETRY_ATTEMPTS`, and `v0::alloc`. Keep `@c_include` in
   the umbrella. Add the file to the umbrella and remove the moved alloc code.
   Gate, commit.
9. Create `v0/mem.xpp` and `v0/str.xpp` with explicit roots. Move only those
   modules and add them to the umbrella. Gate, commit.
10. Create `v0/vec.xpp`, `v0/io.xpp` and `v0/print.xpp` with explicit roots.
    Move those modules and add them to the umbrella. Gate, commit.
11. Finish `include/libAether.xpp` as an umbrella: `@c_include`, one
    `@static_include` list, and an explicit `pub module libAether` root
    declaration. Remove all inline module definitions. Gate, commit.

### C. State `@static_root` in every production module

12. Wrap `shared/text.xpp`, `shared/source.xpp`, `shared/token.xpp` and
    `shared/ast.xpp` in explicit root modules named after their stems. Gate,
    commit.
13. Wrap `shared/diag.xpp`, `shared/lexer.xpp`, `shared/dump.xpp` and
    `shared/apex_host.xpp` in explicit root modules. Gate, commit.
14. Wrap `shared/parser.xpp` in explicit root module `parser`. Gate, commit.
15. Wrap `compiler/process.xpp` in explicit root module `process`. Gate,
    commit.
16. Wrap `interpreter/interp.xpp` in explicit root module `interp`. Gate,
    commit.
17. Wrap `generators/aetherc.xpp` in explicit root module `aetherc`. Gate,
    commit.
18. Wrap `cli.xpp`, `main.xpp`, the four `*_selftest.xpp` files and
    `tests/tester.xpp` in explicit root modules. Compile each self-test file
    and run the gate. Gate, commit.

### D. Templates and type-tag cleanup

19. Add generic `reserve`/`push` helpers to `libAether::v0::vec` and use
    `arena_alloc_type<T>` where it removes raw `sizeof/alignof` casts. Replace
    the hand-written grow loops in the shared frontend files and `apex_host`.
    Gate, commit.
20. Replace the grow loops and raw array casts in `process.xpp` and
    `interp.xpp`. Gate, commit.
21. Replace the grow loops and raw array casts in `aetherc.xpp` and `cli.xpp`;
    remove `ast::au_size`, `au_align`, `au_from_raw` and all remaining raw
    array allocation workarounds. Gate, commit.
22. Replace `AstNode.flags` bit fields with `NodeFlags` named fields and
    helpers across parser, process, interpreter, generator and dump. Gate,
    commit.
23. Replace the folded value fields (`value`, `fvalue`, `svalue` and bits
    4/8/16) with `FoldedValue` and set/get helpers across the comptime pass,
    generator and dump. Gate, commit.
24. Replace `TypeEntry.kind`, `ProcSym.section`/`flags` and `aetherc::Sym`
    magic flag bits with real enums, flag structs and helpers. Gate, commit.
25. Convert the scalar interpreter value variants (Void, Int, Float, Str, Ptr)
    to proper X++ typed value variants/helpers. Update all tag checks and
    constructors in `interp.xpp`. Gate, commit.
26. Convert the remaining interpreter value variants (Struct, EnumStruct,
    Array, Fn, TokList, AstNodeHandle, Closure), remove `ValueTag`, and gate.
    Commit.

### E. Comptime, macros and APEX use

27. Put token/AST metadata in one source table and use comptime/macros to
    generate `token_kind_word`, `node_kind_name`, keyword/type-keyword lists
    and AST dump metadata. Keep every returned string byte-identical. Gate,
    commit.
28. Do the same for diagnostic code words, `--explain` text, builtin type
    names and builtin C maps (`process` and `aetherc`). Gate, commit.
29. Use macros to replace repeated C emitter blocks in `aetherc.xpp` and
    repeated AST setup in `parser.xpp`, only where the source gets shorter.
    Gate, commit.
30. Add `code/v0/shared/typetext.xpp` with a cached APEX pattern for type
    texts and a differential check in an existing self-test. Wire it into
    `main.xpp` and the self-test include lists. Gate, commit.
31. Replace the hand-written type-text scanners in `process.xpp` with
    `typetext`. Gate, commit.
32. Replace the type-text parsing in `interp.xpp` with `typetext`. Gate,
    commit.
33. Replace the type-text mapping helpers in `aetherc.xpp` with `typetext`.
    Gate, commit.
34. Use cached APEX token-unit patterns for selected repeated parser
    recognizers. Keep hand-written diagnostics and recovery. Keep only
    patterns that remove boilerplate and keep diagnostics byte-identical.
    Gate, commit.
35. Final cleanup: remove dead helpers, workaround comments and obsolete
    paths; update this plan (mark all steps done), `01-layout.md` and
    `13-apex-plan.md` references; fresh build from the store binary; update
    the store; run the full gate one last time. Commit.

# 07 — AST macros, APEX, and future comptime

Status: `[agreed]` Parser keeps the full token array and spans so macros are
easy later. `[agreed]` Macros (comptime functions that emit code) will get the
same AST that Catpp gives its consumers, plus quality-of-life tools such as
APEX. Details are `[proposed]` / `[open]`.

## Context

APEX means Aether Parsing Expression. It is a typed, PEG-like pattern system.
See `C:\Claude-Memory\projects\apex-spec.md`. It can describe patterns and
structured text with typed slots, forward references, lazy repetition and
`where` constraints. A future standalone Aether/APEX library is planned.

In X++, APEX is intended as a tool for macros: a macro can inspect or match
the AST and produce new code. `emit` belongs to Catpp, not rXPP.

## Current v0 macro syntax

A comptime function expands code with scoped `emit { ... };`. The same scoped
form works in statement, declaration and member positions, and in expression
position:

```xpp
comptime u32 double_of(u32 n) {
    return emit { n * 2 };
};
```

`emit { ... };` only emits tokens and AST. In statement, declaration and member
position its inner source is parsed as statements, declarations or members. In
expression position it is parsed as an expression. Macro parameters are replaced
by the actual argument text at the call site. `emit("...")` and `emit_expr(...)`
do not exist; a call to either reports E4017. Generated code keeps the origin
chain: macro definition, emit scope and macro call site.

## v0 preparation (no macros yet)

Even without `emit`, v0 must keep these so macros are easy to add:

1. **Full token array** — every token kept in memory with its source span,
   not discarded after parsing.
2. **Stable AST node ids** — each node has an id, a span, and child links.
   Macros and tools can refer to nodes by id.
3. **Trivia and comments** — keep comments and whitespace positions so a macro
   can preserve formatting.
4. **Public AST dump** — the same tree used by `--dAST` is the AST a macro
   will receive. One AST model, no separate "macro AST".
5. **Spans on every node** — so errors inside generated code can point back
   to the macro call site (with an "expanded from" note).

## Later design (outline only)

- A macro is a comptime function marked in some way. It receives an AST node
  (or the whole translation unit) and returns tokens or AST nodes to insert.
- Generated code carries a span chain: generated node -> macro call site.
- `emit` inserts nodes into the current unit at a marked point.
- APEX may be exposed as a library (`libAether`) that builds matchers against
  token/AST streams. Not part of v0.
- The interpreter will run comptime macro code, so the interpreter must be
  able to call back into the compiler's AST and token services. Define a
  narrow host interface later.

## Open questions

- Exact macro syntax and where `emit` is valid.
- Does a macro return tokens, AST nodes, or source text? (Tokens/AST preferred
  so spans are kept.)
- How APEX patterns are compiled and cached.
- How errors inside macro expansions are reported.

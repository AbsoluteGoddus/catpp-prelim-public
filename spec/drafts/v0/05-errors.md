# 05 — Errors and diagnostics

Status: `[agreed]` Catpp uses an error layout like rXPP but its **own** code
table. It does not reuse rXPP codes. Ranges are `[agreed]`; exact numbers are
`[open]`. Full catalog: `error-catalog.md` in this folder.

## Format

```text
error[E2003]: expected `;`, found `}`
 --> src/main.xpp:12:1
   |
11 |     return value
   |                 ^
12 | };
   | ^
   = help: add `;` after the statement
```

- One error = one code, one span (file, line, column, length), message, notes,
  optional help.
- Line and column start at 1. Spans point into the X++ source, also for errors
  raised during processing or from a generator.
- Color only on a terminal and when `NO_COLOR` is unset.
- `--explain E####` prints a longer explanation.
- Warnings use the same layout with `warning[W####]`.

## Code ranges

| Range | Area |
|---|---|
| `E1xxx` | Reserved for the lexer |
| `E2xxx`–`E4xxx` | Reserved for the parser and everything after it (names, types, generics, extensions, modules, includes, comptime, processing) |
| `E5xxx` | Reserved for `AetherC` |
| `E6xxx` | Reserved for `AetherLLVM` |
| `R1xxx` | Interpreter runtime errors (`[agreed]`) |
| `W1xxx` | Warnings from any stage (`[agreed]`) |

`E1xxx` is lexer only. The parser and all later stages use `E2xxx`–`E4xxx`.
Backend errors are separate per generator: `E5xxx` for `AetherC`, `E6xxx` for
`AetherLLVM`.

## Error object

```text
Diagnostic:
  code:     u32          (e.g. 2003)
  severity: error | warning
  message:  string view
  span:     SourceSpan
  notes:    list of strings
  help:     optional string
```

Compiler stages return a list of diagnostics, not strings. A fatal error stops
the stage; recoverable errors are collected. The CLI renders them.

## Runtime errors (interpreter)

- `[agreed]` Same layout, range `R1xxx`, plus a call stack (innermost first)
  with function names and call-site spans.
- Example: `runtime error[R1001]: call to null function pointer`.

## Open questions

- `[proposed]` Should warnings be on by default, and can they become errors
  with a flag (like `-Werror`)? Proposal: on by default, no flag in v0.
- Does `AetherC` pass errors from the C compiler back in this format? Proposal:
  yes, as `E5xxx` with the X++ span that started the generator.

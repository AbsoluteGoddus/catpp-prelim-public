# Catpp error catalog

Status: draft. Ranges are `[agreed]`. Exact codes and messages are `[open]` and
will be filled as each stage is built. rXPP codes do not carry over.

## Ranges

| Range | Owner |
|---|---|
| `E1xxx` | Lexer |
| `E2xxx`–`E4xxx` | Parser and every later compiler stage (names, types, generics, extensions, modules, includes, comptime, processing) |
| `E5xxx` | `AetherC` generator |
| `E6xxx` | `AetherLLVM` generator |
| `R1xxx` | Interpreter runtime errors |
| `W1xxx` | Warnings from any stage |

## Format

```text
error[E1001]: invalid character `$`
 --> src/main.xpp:3:5
   |
3 |     $x
   |     ^
```

The `--explain E####` text for each code lives with this catalog when codes are
added. A code is never reused for a different meaning after it is published.

## E1xxx — Lexer

| Code | Meaning | Cause / remedy |
|---|---|---|
| `E1001` | Invalid character | The source has a character that is not part of X++ tokens. Remove it or use a valid token. |
| `E1002` | Invalid literal | A number, character or string literal is malformed. Fix the literal. |
| `E1003` | Unterminated string or character literal | A quote is not closed. Add the closing quote. |
| `E1004` | Unterminated block comment | A `/*` has no matching `*/`. Close the comment. |
| `E1005` | Invalid escape sequence | The escape after `\` is unknown. Use a valid escape. |

## E2xxx–E4xxx — Parser and later stages

Proposed split (exact numbers `[open]`):

| Sub-range | Stage |
|---|---|
| `E2xxx` | Parser (unexpected token, missing `;`, unmatched delimiter, bad declaration) |
| `E3xxx` | Names, scopes, modules, includes |
| `E4xxx` | Types, generics, extensions, comptime, processing |

Example entries:

| Code | Meaning | Cause / remedy |
|---|---|---|
| `E2001` | Unexpected token | A token cannot appear at this point. Check for missing punctuation or wrong order. |
| `E2002` | Unexpected end of file | More source was expected. Finish the construct. |
| `E2003` | Missing semicolon | A statement or declaration needs `;`. Add it before the highlighted token. |
| `E2004` | Unmatched delimiter | A closing bracket, brace or parenthesis has no opener. Fix the pair. |
| `E2005` | Invalid module declaration | A `module` block is malformed. Fix the name or braces. |
| `E2010` | Legacy extern syntax | `extern "C"` (without parentheses) is not valid X++; only `extern("C")` is valid. Write `extern("C")` for blocks, namespaces and single declarations, including macro- and trait-emitted code. |
| `E3001` | Unknown name | No declaration with this name is visible. Check spelling and scope. |
| `E3002` | Private item access | The item is not public outside its module. Mark it `pub` or move it. |
| `E3003` | Include failure | A file was not found or the include path is not valid. Use a readable relative `.xpp` path. |
| `E4001` | Type mismatch | A value does not fit the target type. Add an explicit conversion. |
| `E4002` | Bad extension | A required method is missing, a target is invalid or a method collides. Fix the extension or target. |
| `E3004` | Invalid lambda capture | A lambda capture is invalid, or a capturing lambda is used as a function pointer or thread entry. Use a captureless lambda or store the closure with `let`. |
| `E4003` | Bad comptime argument | A generic argument is not valid for its parameter. Fix the argument. |
| `E4004` | Comptime error | A comptime value or comptime call is not valid. |
| `E4005` | Thread work at compile time | Threads, mutexes and atomics cannot be used in comptime code. Move the work to a runtime function. |
| `E4007` | Invalid operator | `operator.` or `operator->` has a wrong signature, is missing for a member access, or an `operator->` chain never reaches a pointer. Fix the declaration or use a visible member. |
| `E4013` | APEX source file error | `apex_file` cannot read the APEX source file. Check the relative path and the file. |
| `E4017` | String emit form removed | `emit("...")` and `emit_expr("...")` are not valid. Write `emit { ... };` for statements, declarations, members and expressions. |
| `E4018` | Block trait rejected the block | The trait body called `trait_reject(message)` for this block. Change the block or arguments to satisfy the trait. |
| `E4019` | Block trait depth limit reached | A trait applies itself or nested trait applications exceed the expansion depth limit (8). Stop the trait from applying itself. |
| `E4020` | Bad block trait application | The trait is unknown, its argument count or type is wrong, an argument is not a comptime value, a trait failed at comptime, or its emit text did not parse. Declare the trait, pass the right number of constant arguments of the right types, and check the trait body. |
| `E4021` | Bad conversion | A conversion operator is missing, is explicit in normal code, is implicit in a `safe` block, or needs more than one step. Declare `implicit` or `explicit operator T()`, write the conversion out, or use `x.as<T>()?`. |
| `E4022` | Chained comparison is not allowed | `a != b != c` has no meaning; only `==` chains are allowed. Write separate comparisons. |
| `E4023` | Value is not Sendable | `SendableVar` accepts only `Sendable` values; `Var` is not `Sendable`. Pass a primitive, a `Sendable` struct, or copy to a `Sendable` type. |
| `E4024` | Chained assignment needs Copyable | `a = b = c` needs the middle value type to be `Copyable`. Add `extend T by Copyable;` or write separate assignments. |
| `E4025` | Equality needs operator == | `==` uses the type's `operator ==` and never converts on its own. Declare `operator ==` for the type or for every pair in an `==` chain. |
| `E4033` | Block trait argument read out of range | `trait_args(index)` was called with an index that was not supplied to the current trait, is negative, or is not an integer. Pass the argument in the trait application and use an index from 0 to `trait_arg_count() - 1`. |

## E5xxx — AetherC

| Code | Meaning | Cause / remedy |
|---|---|---|
| `E5001` | Unsupported construct in C generator | `AetherC` cannot emit this AST node yet. Use a supported construct or extend the generator. |
| `E5002` | C compiler failure | The generated C did not compile. The report includes the C compiler detail and the X++ span. |
| `E5003` | Output write failure | The output file cannot be written. Check the path and permissions. |

## E6xxx — AetherLLVM

Reserved. Codes are added with the `AetherLLVM` generator.

## R1xxx — Interpreter runtime errors

Format: `runtime error[R1001]: ...`, with a call stack after the location.
Exact codes and messages are `[open]` and added with the interpreter.

| Code | Meaning | Cause / remedy |
|---|---|---|
| `R1001` | Call to null function pointer | A function pointer is null. Check it before the call. |
| `R1002` | Division by zero | A division or modulo has a zero divisor. Check the divisor. |
| `R1003` | Index out of bounds | An array index is outside its length. Check the index. |
| `R1004` | Out of memory | An allocation failed after all retry attempts. Use a smaller input or a larger limit. |
| `R1005` | Unsupported construct | The interpreter does not support this construct or operation. |
| `R1006` | Unknown extern C function | An `extern("C")` function has no interpreter router. The math, stdio, allocation, `Var` and `catpp_*` helpers listed in `06-language-v0.md` are routed; other C externs are unsupported in `--interp`. Use `-g AetherC` for those. |
| `R1007` | Bad value or argument | An argument or value is not valid for the operation. |
| `R1008` | Thread already joined | `wait()` was called on a thread that is already joined. Call `wait()` once. |
| `R1009` | Thread cannot join itself | A thread called `wait()` on itself. Wait from outside its entry. |
| `R1010` | Cannot start thread | A thread could not be created, launched or waited on before launch. |
| `R1011` | Var conversion failed | A `Var` is empty, misses a key, or does not convert exactly to the requested type. Check the value with `as<T>()` before converting. |

## W1xxx — Warnings

Format: `warning[W1001]: ...`. Warnings are on by default (`[proposed]`).
Exact codes and messages are `[open]` and added with each check.

| Code | Meaning | Cause / remedy |
|---|---|---|
| `W1001` | Unused local variable | A local variable is never read. Remove it or use it. |
| `W1002` | Unmarked conversion operator | A conversion operator has no `implicit` or `explicit` mark. It acts as `implicit`. Write `implicit operator T()` or `explicit operator T()`. |

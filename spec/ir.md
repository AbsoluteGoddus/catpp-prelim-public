# Cat++ flow IR (version 3)

Design, 2026-12-26, corrected against `claude-work-assignments/02-ir-code-review/Report.md`. Not implemented yet. Where this file and the compiler disagree about existing behaviour, the compiler (AetherC) is right: ask in your `comm.md`.

## Rules for implementers
- Build in the order under "Steps". Build the flow IR only.
- The IR keeps today's AetherC behaviour, including `safe`, contracts, `?`, `!`, `?!` and `max N`, which exist today.
- If something cannot be expressed: ask in `comm.md` with a proposed fix and carry on with independent work. Never invent an instruction or type.

## 1. Input
There is no typed tree and no monomorphised-unit table. Input is the AST units, `process::Program`, the `SourceManager` and arena, after `run_comptime`. Lowering therefore includes building types (from type text and symbols) and instantiating generics, as AetherC does today. The result contains no generics.

## 2. Data layout
- References are `u32` indices; `0xFFFFFFFF` is none; overflow is a compile error. No pointers between IR objects. Lists are `(offset, count)` into arenas.
- Terminators are the last instruction of their block and have spans, scopes and origins.

```
Module    { types, values, strings, files, spans, origins, functions, globals, directives, init_fn }
Function  { name, signature, locals, blocks, insts, inst_span, inst_scope, inst_origin, scopes, clauses, ... }
Signature { params, result, extern_c, variadic }
Local     { type, name?, mutable, safe, span }     // %0 result, then parameters
Scope     { parent?, safe, hard_safe, span }
Origin    { mirrors GenFrame: macro span, emit span, call span, site span, name, kind, parent }
Global    { name, type, mutable }                  // set by init_fn, in global_init_order
directives: c_include, c_link, axiom registrations
```

## 3. Types and values
Interned by structure, named types by qualified name, each with `copy` and `drop_fn?`, both computed by a type stage in lowering.
`bool, c8, c32, integers, floats, unit, never, ptr, ref, array{data,length}, tuple, struct, enum(variants, tag values), fnptr`.
Strings keep today's representation. `Result` is the user's `enum struct`; lowering uses its real variants, fields and conversion operators. Layout and calling convention stay with AetherC.

## 4. Places, operands, rvalues
```
Projection = .N | .* | [%local] | as N
Operand    = copy Place | move Place | const Value
Rvalue     = use | neg | not | add|sub|mul|div|rem(mode) | shl|shr | and|or|xor
           | eq|ne|lt|le|gt|ge | cast(kind) | aggregate(T, variant?) | ref(shared|mut) | tag
mode       = wrap | checked
```
`checked` yields `(T, bool)`. `&&`/`||` become branches. Evaluation is left to right, each place once. `as N` only after a `switch` selected variant N.

**Safety is decided during lowering** with the rules of `ae_type_safe`, `ae_node_safe` and `ae_expr_safe`, including `--release` and hard-safe blocks: the instruction is written as `checked` or `wrap`. Later passes do not re-derive it.

## 5. Terminators
`goto`, `branch`, `switch`, `call` (ends its block; optional result and successor), `check cond, kind, clause?, msg -> ok, fail`, `drop Place -> next`, `trap kind, msg`, `unreachable`, `return`. Plain instructions: `Place = Rvalue`, `live`, `dead`.

`break`, `continue`, `break(n)`, `goto` and `goto case` are all `goto`.

**Step 6 addition:** `call` may carry an optional callee operand for indirect calls through function pointers or closures: `call Operand(args) -> place? next`. The existing direct form `call #fn(args)` stays unchanged, so previously lowered IR stays valid. The text form prints `call_operand Operand(...)`; the verifier checks that the callee operand has `fnptr` type and checks the arguments and result against that `fnptr` signature.

## 6. Checks, contracts, `?` `!` `?!`
- Check kinds AetherC has today: `overflow` (`+` and `-` only), `start`, `end`. `err` follows once the front end has it. Bounds, division and conversion checks are not emitted today; do not add them.
- A failing overflow check calls the runtime helper that runs the registered overflow callback, then stops.
- Clause `{ id, kind, reason?, lax, proven, span }`. `start` and `end` lower to ordinary blocks. Locals declared in `start` are ordinary locals visible afterwards. `#res` is a hidden local. `lax proof` sets `lax` on its clauses.
- All returns, including `?`, go to one exit block that runs `end` (or `err`) checks and drops. This needs task 06 done first.
- `?`: switch on the tag; on error run callbacks left to right, call the conversion operator, set `%0`, go to the exit.
- `!`: on error run callbacks, then `trap unwrap, reason`.
- `?!`: project the value with no check.

## 7. Drops and moves
Lowering emits `drop` wherever AetherC does after task 06: every scope exit including `break`, `continue`, `?` and contract returns, and before assigning over a live value. A trap runs no drops. Move check, drop flags and borrow check come when `move` exists in the front end.

## 8. Prover
The existing AST prover runs before lowering and stays. Proven clauses are not emitted. A prover over the IR is later work.

## 9. Text form and verifier
`--dIR` prints the IR, stable across runs, `\n` endings, no addresses or absolute paths.
The verifier runs after lowering and after each pass in test builds, and reports all errors: blocks end in exactly one terminator; targets and indices exist; types match; call arguments match the signature (extra ones only if variadic); `check`/`branch` conditions are `bool`; `copy` only on copy types; `%0` is assigned before `return`.

## 10. Steps
The IR-to-C path is the default for `-g AetherC`. Source that cannot yet be lowered falls back silently to the old direct C generator. `--use-c` forces the old direct generator. `--use-ir` is accepted as a no-op alias. Set `CATPP_IR_LOG=1` to print every fallback reason and a final `IR_SUMMARY` line with files lowered, files fallen back, and reasons.
1. Data structures, printer, verifier. Test: hand-built modules, golden dumps, one rejected module per rule.
2. Types, functions, calls, arithmetic, branches, checks. Test: dumps verify and are identical on two runs.
3. Everything else in today's language. Test: the same over the test suite.
4. AetherC emits from the IR. Test: full suite with `--use-ir`; selfhost stages identical.
5. Make the IR path the default. Done: `--use-c` keeps the old direct generator; `--use-ir` is a no-op alias; the silent fallback stays until step 10.

Later, each designed first: interpreter on the IR, move check, borrow check, IR prover, LLVM.

## Open
Slices and `len`, `invariant`, `suspend`/`resume`, `Var`, atomics, untyped and typed layers, generic checking.
Step 6 keeps `suspend` and type-invariant runtime checks out of the IR; lowering reports a clear `not yet lowered` diagnostic for them.

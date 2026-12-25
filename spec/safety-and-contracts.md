# X++ safety and contracts

Design notes, 2026-12-23. This is language design, not a description of what Cat++ implements.

**Rule for implementers:** build only what is under "Decided". Do not implement anything under "Proposed" or "Open" without asking.

X++ should be partly optimized for use by AI.

## Decided

### `safe`
- `safe` is a block trait (usable on blocks, classes, namespaces, modules) and also a type attribute.
- The compiler should assume as little as possible in `safe` code.
- A literal needs a suffix (`10u32`) where its type is not already defined. `u32 x = 10;` is fine.

### Traits
- `comptime(...) trait name(...) { ... };` is a macro that runs over the whole block using it and receives the block's type.
- Order matters. Traits apply left to right.
- Implemented syntax, received block API, supported targets, guard rules and implementation order: [block-traits.md](block-traits.md).

### Literals
- A literal takes the smallest fitting type, unsigned first: unsigned if non-negative, else signed.
- Literals coerce to a defined type when used in an operation (outside the `safe` restriction above).
- Later, with IRs: the type must also cover the largest value reachable at comptime or proven by proofs.

### Overflow
- Plain `+` and `-` allow overflow and underflow by default.
- On `safe` types and in `safe` blocks they are checked. In dev builds a failure calls a callback, then exits.
- Release builds loosen the checks and warn on each potential overflow or underflow. `safe` blocks keep full checks.
- Primitives get `add(n)` and `sub(n)`, which guard against overflow and underflow.

### Contracts
- Allowed everywhere, required in `safe` blocks. By convention at the very start of the function body.
- Sigil is `§`. `@use_at_for_contracts: true;` switches to `@`.
- Clause IDs are written by hand. Subclauses (`§2.1`) are visual grouping only. Every clause must hold.

```
§1: {
    start: { u32 before = len; before < capacity; };
    end:   { len == before + 1u32; };
};
```

- `start` holds conditions on the original values and may declare copies of them; `end` can read those. This replaces `requires`/`ensures` and `old()`.
- A failing `start` is the caller's fault, a failing `end` the function's. A clause may have only one of the two blocks.
- The return value is `#res` in `end`. Names starting with `#` are not ordinary identifiers.

- Clause code is forced into a `safe` block with the highest restrictions.
- A proof only guarantees itself. A restricted input must be provably inside the restriction.

### `lax proof`
- For facts that are true but cannot be proven, such as hardware or C results. Syntax: `lax proof("reason") { ... };`.
- The clauses inside are trusted by the prover and checked at runtime, in release builds too.
- Allowed in `safe`. Every use is listed in the build report.
- Every use warns (`xpp-lax-proof`), even when the fact is unprovable. A clause that could have been proven also warns (`xpp-redundant-lax-proof`).
- `xpp-lax-proof` may be demoted one block at a time with a reason, never for a whole module. It stays in the build report.

### Loops
- A loop needs a clear bound, or a limit written `max N` after the condition.
- `while (true)` is banned in `safe` only.
- Loop invariants are required in `safe` only when a later clause cannot be proven without one.

### Ownership and borrowing
- Borrow checker at roughly Rust's level. Lifetimes are implicit.
- `Moveable` and `Copyable` are separate extensions. Types with destructors must declare `Moveable` to be moved.
- Primitives are `Copyable` built in. Structs declare it.
- `move` is a function: `move(a)`. A mutable borrow is written `&ref a`.
- Writing `move(...)` and `&ref` at the call site is required in `safe` by default, optional elsewhere.
- `copy(a)` must be written in `safe` only for custom copies.

### Type invariants
- Declared as a `§` clause on the type. Fields used in it are private.
- May only be broken inside the type's own methods, inside `suspend [§1, §2] { ... }`.
- `suspend` gives a warning. Early exit needs proof that the invariant holds. Passing `self` inside is forbidden.
- Unproven invariants are checked at runtime after constructors, after `&ref` methods, at the end of `suspend`, and before the value is passed on. Release keeps these checks in `safe` code.

### Diagnostic levels
- `#demote("id", level, "reason")` applies to the next symbol: a module (all contents), a function, or an expression.
- Errors can never be demoted. Anything can be promoted. A warning promoted to an error cannot be demoted again.
- The reason is required in `safe`.
- Suppress by demoting to `xpp::Level::debug`, e.g. ID `xpp-suppressed-invariant`.

### Parsing and errors
- `@force_parse: true;` (module attribute) recursively parses every symbol, including included and child files.
- Errors use `Result<T, E>`, as in Rust.

### Defined behaviour
- Indexing returns a `Result` by default, including `operator [](n)`, `.at(n)` on libAether types and typed arrays such as `u32[]`. Indexing never traps or throws by itself; to trap, check the result.
- Error handling is explicit everywhere.
- Postfix operators on a `Result`: `x?` passes the error on, `x!` traps on error, `x?!` is proven access (no runtime check, compile error without a proof).
- `!` takes an optional reason, required in `safe`: `xs[i]!("index comes from the header")`.
- Indexed writes use the same operators: `xs[i]? = 5u32;`. `a!=b` still means not equal, so write `xs[i]! = 5u32;` with a space.
- Uninitialised is written `u32 x = null;`. Reading before assignment is a compile error. The null pointer is `nullptr`.
- Expressions are evaluated left to right.

### Generics and references
- Generic and comptime syntax is `name<...>`.
- Extensions are bounds and can be used as "types": `T do_smth<T: (Moveable + MyFoo) | (Copyable + MyBar)>(...)`. `+` means and, `|` means or.
- A generic body may only use what its bounds promise in `safe`. Elsewhere, each instantiation is checked, as with C++ templates.
- **Template body diagnostics (Decided, wave 5).** A template body that uses a parameter outside its bounds, or a template that cannot instantiate, must always name the template and the parameter, and say which bound it broke. A bare `instantiation failed` is a defect, not a valid diagnostic. The compiler emits `E3007` with the template name, template parameter, broken bound (trait or `type`), the operation that needed it and the concrete type. This applies to both the interpreter and AetherC, so both give the same diagnostic and exit code.
- With alternative bounds, `if comptime (T: Queue)` selects what only one alternative offers. Without it, `safe` code may only use what all alternatives share.
- `+` binds tighter than `|`. `safe` requires parentheses when both are used.
- A returned reference with no body to infer from borrows from all reference arguments.

### Concurrency
- `Sendable` (may move to another thread) and `Shareable` (may be borrowed by several threads) are extensions declared in `xpp::async`.
- Types declare them; they are not inferred. The compiler verifies them: a struct is only `Sendable` or `Shareable` if its fields allow it.
- `Mutex<T>` owns its value. `guarded_by` may come later.
- Scoped threads join at the end of their block, so they may borrow local data.
- A detected data race is a warning outside `safe` and an error in `safe`.
- Atomics use the C++ memory model underneath; the interface need not look like C++.
- Ordering is sequentially consistent by default. Weaker orderings are written out and need a reason in `safe`.
- In `safe`, taking two locks at once requires a declared order, e.g. `§1 lock_order: [accounts, log];`.

### Confirmed details
- Clause code is full X++, like comptime, but may only use functions and objects that are in a `safe` block. It must be pure and terminate.
- Reaching a `max N` limit is an error, never a silent exit.
- The body of a bounded `for` loop may not change the counter in `safe`, and the counter may not wrap.
- `safe u32 + u32` gives a `safe u32`.
- `add(n)` returns a `Result`, with `wrapping_add` and `saturating_add` beside it.
- No implicit conversions in `safe`.
- A child module cannot switch `@force_parse` off.
- A failed runtime clause check traps and names the function and clause ID. Traps are for bugs, `Result` is for expected errors. Plain `+` still traps in `safe`.

## Implementation order
1. The `safe` trait with overflow checks and literal rules. Test: the same overflow traps in a `safe` block and wraps outside it; a bare literal with no defined type fails to compile in `safe`.
2. `§` clauses checked at runtime only (`start`, `end`, `#res`), without a prover. Test: a failing `start` blames the caller, a failing `end` blames the function, and both name the clause ID.

## Open
- Per-bit borrow tracking (possible later addition).

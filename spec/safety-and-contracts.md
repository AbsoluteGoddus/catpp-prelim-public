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
§1: { start: { u32 before = len; before < capacity; }; };
§2: { end:   { len == before + 1u32; }; };
§3: { err:   { len == before; }; };
```

- Every clause has exactly one timing: `start`, `end`, `err` (or a later one). It may check several things, e.g. `v > 0 && v != 10;`.
- `end` runs on success, where `#res` is the success value. `err` runs when the function returns an error, where `#res` is the error value, including when `?` forwards the error.

- `start` holds conditions on the original values and may declare copies of them; `end` can read those. This replaces `requires`/`ensures` and `old()`.
- A failing `start` is the caller's fault, a failing `end` the function's. Copies declared in `start` are readable in later `end` and `err` clauses.
- A `start` condition that depends only on parameters is a duty on callers. The prover warns `xpp-unproven-clause` at each call site that cannot show the condition from the facts there, and stays silent on the function itself. It also stays silent on the function when every call site proves the condition, and when the function has no call sites yet (for example a library function with no callers in the build).
- `end` and `err` conditions keep their in-function proof. A `start` condition that mixes parameter-only parts with computed values keeps the in-function check; only its parameter-only part is a call-site duty. A clause on an interface or callback with no visible call sites does not warn on the function.
- `lax proof("reason")` on a call site downgrades its call-site warning to `xpp-lax-proof`. `#demote`/`#promote` on the function apply to the call-site warnings caused by that function's `start` clause.
- The return value is `#res` in `end`, and the error value is `#res` in `err`. Names starting with `#` are not ordinary identifiers.

- Clause code is forced into a `safe` block with the highest restrictions.
- A proof only guarantees itself. A restricted input must be provably inside the restriction.

### `lax proof`
- For facts that are true but cannot be proven, such as hardware or C results. Syntax: `lax proof("reason") { ... };`.
- The clauses inside are trusted by the prover and checked at runtime, in release builds too.
- Allowed in `safe`. Every use is listed in the build report (`--report` lists each use on stderr, including demoted ones).
- Every use warns (`xpp-lax-proof`), even when the fact is unprovable. A clause that could have been proven also warns (`xpp-redundant-lax-proof`).
- `xpp-lax-proof` may be demoted one block at a time with a reason, never for a whole module; a module, function or type target reports `E4040`. It stays in the build report.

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
- For types with a destructor, copying from an lvalue calls the copy constructor `T(const T&)`: in initialization (`T b = a;`), for by-value call arguments, and for field or enum payload initializers. Temporary values and returned locals are moved or built in place, not copied.
- `a = b;` calls `operator=` when declared. Otherwise it destroys the old `a` and copy-constructs from `b`; self-assignment `a = a;` is a no-op.
- Without a copy constructor (and `operator=` for assignment), copying a type with a destructor is error `E4047` unless written `move(x)`. A declared copy constructor makes the type copyable; a `Copyable` marker alone does not copy anything.

### Type invariants
- Declared as a `§` clause on a struct, an `enum struct`, or a generic struct; generic instantiations inherit the clauses, e.g. `§1: { invariant: { value >= 0i32; }; };`.
  The clause holds one `invariant:` block with one or more conditions separated
  by `;`. The block is `safe` code and may use the type's private fields.
- Fields of a type with a type invariant that are not marked `pub` are private
  to that type: only its own methods and invariant may read or write them.
  Access from outside the type, including a struct literal, is `E3002`.
  Functions in the same module are also outside the type.
- A method may suspend selected clauses for a block with
  `suspend [§1, §2] { ... }` (inside a method of an invariant type only,
  otherwise `E4042`). `suspend` warns `xpp-suspend` (code 9009).
  A `suspend` block cannot leave the method early with `return`, `break`,
  `continue` or `goto`, and cannot pass `this` (or `&this`) to a call: both are
  `E4043`. A malformed clause, unknown clause id in `suspend`, duplicate id or
  empty invariant block is `E4042`.
- No static proof of struct invariants exists yet, so every invariant clause
  warns `xpp-unproven-invariant` (code 9008) once with
  `type invariant §N on Type is not proven: runtime check kept`.
  Both backends always keep the runtime check, and both warn on the same
  clause. `#demote`/`#promote` apply to the warning as usual.
- Runtime checks run after construction (constructor and struct initializer),
  on every normal return from a method (destructors are skipped), at the exit
  of a `suspend` block for the listed clauses, and on every value passed as a
  call argument before the callee body runs. While a clause is suspended
  inside the block, method exits do not recheck it. A failed check traps in
  both backends; the AetherC trap names the type and the interpreter reports
  `R1013` with `trap: type invariant §N failed for Type`. Release keeps these
  checks in `safe` code.

### Diagnostic levels
- `#demote("id", level, "reason")` and `#promote("id", level, "reason")` apply to the next symbol: a module (all contents), a function, a statement, or an expression statement. Directives are written before the symbol; an inline directive inside an expression such as `return #demote(...) expr;` is not parsed.
- Accepted level names are `debug`, `note`, `off`, `warning`, `warn`, and `error`, written bare or as a path such as `xpp::Level::off`. An unknown level name is a compile error (`E4039`).
- Errors can never be demoted. Anything can be promoted. A warning promoted to an error cannot be demoted again; a `#demote` that targets a diagnostic an enclosing `#promote` already raised to an error gives a warning (`W1004`).
- The reason is required everywhere, not only in `safe`. An empty reason is `E4029`.
- Suppress by demoting to `xpp::Level::debug`, e.g. ID `xpp-suppressed-invariant`.

### Parsing and errors
- `@force_parse: true;` (module attribute) recursively parses every symbol, including included and child files.
- Errors use `Result<T, E>`, as in Rust.

### Defined behaviour
- Indexing returns a `Result` by default, including `operator [](n)`, `.at(n)` on libAether types and typed arrays such as `u32[]`. Indexing never traps or throws by itself; to trap, check the result.
- Error handling is explicit everywhere.
- `?` converts between error types through declared conversion operators; without one it is a compile error. In `safe` the target is named: `read_file("app.cfg")?<AppError>`.
- By convention the original error is kept as a payload, e.g. `AppError::Io(e)`. Errors are never wrapped automatically.
- Postfix operators on a `Result`: `x?` passes the error on, `x!` traps on error, `x?!` is proven access (no runtime check, compile error without a proof).
- `!` takes an optional reason, required in `safe`: `xs[i]!("index comes from the header")`.
- `?` and `!` can call callbacks on error: `x?[log_error, count_failure]<AppError>` and `x![log_error]("reason")`. Callbacks run left to right, then the error is passed on or the program traps.
- A callback has the form `void callback(const E& err)` and gets the original error, before conversion. It cannot change what happens next. Lambdas are allowed.
- Indexed writes use the same operators: `xs[i]? = 5u32;`. `a!=b` still means not equal, so write `xs[i]! = 5u32;` with a space.
- Uninitialised is written `u32 x = null;`. Reading before assignment is a compile error (`E4037`). The accepted forms in wave 14 are: a local declaration with a non-`null` initializer is initialized; `T x = null;` starts uninitialized; an assignment `x = value;` marks `x` initialized for later reads on the same path; reading `x` in an expression before that assignment reports `E4037` naming `x`. The check applies in normal and `safe` code in both backends. The null pointer is `nullptr`.
- Expressions are evaluated left to right.

### Generics and references
- Generic and comptime syntax is `name<...>`.
- Extensions are bounds and can be used as "types": `T do_smth<T: (Moveable + MyFoo) | (Copyable + MyBar)>(...)`. `+` means and, `|` means or. `+` binds tighter than `|`, and parentheses group bounds, for example `T: A + B` or `T: A | (B + C)`. In `safe` code a bound that uses both `+` and `|` at the same level must be parenthesized, such as `(A + B) | C`; unparenthesized mixing is `E2006`.
- A generic body may only use what its bounds promise in `safe`. Elsewhere, each instantiation is checked, as with C++ templates. For a `+` bound the body may use any operation promised by either side; for a `|` bound it may use only operations promised by every alternative. An operation outside those promises in a `safe` function, `safe` block or contract is `E3007` naming the template, parameter, bound and operation, with a hint to add a bound or use `if comptime`. This check runs for both backends even if the concrete type happens to have the member.
- **Template body diagnostics (Decided, wave 5).** A template body that uses a parameter outside its bounds, or a template that cannot instantiate, must always name the template and the parameter, and say which bound it broke. A bare `instantiation failed` is a defect, not a valid diagnostic. The compiler emits `E3007` with the template name, template parameter, broken bound (trait or `type`), the operation that needed it and the concrete type. This applies to both the interpreter and AetherC, so both give the same diagnostic and exit code.
- With alternative bounds, `if comptime (T: Trait)` tests whether the instantiated type argument satisfies `Trait` and selects what only one alternative offers. The condition is resolved per instantiation in both backends. The taken branch may use the tested trait's promises in addition to the original bound; the `else` branch removes the tested alternative, so it may use only the remaining alternatives' promises. Without `if comptime`, `safe` code may only use what all alternatives share. Both branches are checked against their narrowed bounds, including when the `else` is omitted (the false path skips the block).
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
- The body of a bounded `for` loop may not change the counter in `safe`, and the counter may not wrap. Wave 14 fixes the accepted forms as `for (u32 i = 0u32; i < n; i = i + 1u32) max N { ... };`, `for (i32 i = 0; i < n; i = i + 1) max N { ... };` and the same forms with a `foreach`/`for` step header; `max N` is required on a loop whose condition is not clearly bounded. In `safe`, changing the counter in the loop body (`i = ...;`, `i++`, `i--`) reports `E4038` naming the counter; the step header is the only place the counter may change. `while (true)` without `max N` remains `E4032`. Counter wrap is covered by the existing `safe` overflow checks.
- `safe u32 + u32` gives a `safe u32`.
- `add(n)` returns a `Result`, with `wrapping_add` and `saturating_add` beside it.
- No implicit conversions in `safe`.
- A child module cannot switch `@force_parse` off.
- A failed runtime clause check traps and names the function and clause ID. Traps are for bugs, `Result` is for expected errors. Plain `+` still traps in `safe`.

## Implementation order
1. The `safe` trait with overflow checks and literal rules. Test: the same overflow traps in a `safe` block and wraps outside it; a bare literal with no defined type fails to compile in `safe`.
2. `§` clauses checked at runtime only (`start`, `end`, `#res`), without a prover. Test: a failing `start` blames the caller, a failing `end` blames the function, and both name the clause ID.
3. After the LSP: static proving, starting with integer comparisons and arithmetic. Test: a proven clause has no runtime check left; one that cannot be proven is reported, never silently accepted.

## Open
- Per-bit borrow tracking (possible later addition). Wave 15 checked this: the spec gives no design for tracking, so no half tracker was built.
- Data-race detection: line 114 states the warning/error rule but defines no detection algorithm or data model; wave 15 left it open.
- Weaker atomics ordering: line 116 requires the ordering to be written out and justified in `safe`, but defines no syntax, names or proof obligation. Wave 15 verified the existing atomics use the sequentially consistent default on both backends (`w15_atomic_sc_*`) and left weaker ordering open.
- Lock-order enforcement: line 117 gives the declaration example `§1 lock_order: [accounts, log];` but does not bind names to lock values/types or define how acquisition is checked. The clause parser still accepts only `start`/`end` blocks, so this stays open.

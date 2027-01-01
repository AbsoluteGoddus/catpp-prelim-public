# Var and type conversions

Design, 2026-12-23. Implementation notes, 2026-12-25.

**Rule for implementers:** build only what is written here. Ask about anything under "Open".

## Var
- The X++ equivalent of `std::any`, a Python variable and a Lua table. Fully dynamic, at runtime and at comptime.
- It is empty, holds one value of any type, or holds a table of named `Var`s. There is no separate array state; an array is just a value.
- Supported value kinds: every integer width and signedness (`u8`, `i8`, `u16`, `i16`, `u32`, `i32`, `u64`, `i64`, `usize`, `isize`, `c8`), `f32`/`f64`, `bool`, `c8*`, `String::View`, and user-defined values copied by value with their type identity. Untyped integer literals are held as `i64`.
- Table members are reached through `operator.`. It never overrides a visible member, so a hidden key is reached with `x["name"]`.
- A missing key is an `Err`, not an empty value (`VarError::Missing`); an empty `Var` gives `VarError::Empty`, and a value of the wrong type or a lossy conversion gives `VarError::WrongType`.
- `x.as<T>()` is the checked extraction and returns `Result<T, VarError>`. `?` on a `Var` in a typed binding is the unchecked extraction: it traps with `R1011` when the conversion fails.
- A user type goes into a `Var` by assignment or construction, for example `Var p = Point { .x = 4 };` or by passing a `Point` where a `Var` is expected. The box copies the value bytes and stores the type tag (the canonical C type name in C, the type id and qualified name in the interpreter) plus the short display name. The value comes out again with `p.as<Point>()`, which checks the type tag and size and returns `WrongType` on mismatch, or with the unchecked typed binding `Point q = p?;`.
- Interface methods: `type_name()` returns the source type name (`"empty"`, `"u32"`, `"String::View"`, `"Point"`, `"table"`, `"missing"`); `to_string()` returns a `String::View` for printing and diagnostics (`"42"`, `"true"`, string bytes, `"<Point>"`, `"{k=v}"`); `is_empty()`, `is_missing()`, `is_table()` query state; `eq(other)` and `operator ==`/`operator !=` compare dynamically. Primitive numbers compare numerically across widths, floats compare with `==`, strings compare bytes and length, objects compare type tag and bytes, and tables compare deeply.
- Implicit conversion is allowed for convenience. Failure stays explicit: `u32 n = x.sides?;`. In `safe` the conversion is written out: `x.sides.as<u32>()?`.
- Implicit numeric conversion only succeeds if the value survives exactly.
- Only declared conversion operators are used (text `"42"` does not become a `u32`), and at most one step.
- `Var` moves by default; copying is written `copy(a)`.
- A `Var` is not sendable across threads by default. `SendableVar` accepts only `Sendable` values.
- Comptime `Var` globals (decided wave 10): a comptime global of type `Var` may only start from a literal table, struct or array value written in the source, for example `Point { .x = 4 }`, `[1u32, 2u32]` or `{ 1u32, 2u32 }`. It may never start from a call such as `make_table()` or `Var::table()`; both backends reject that with the same `E4034` diagnostic. A runtime-initialized `Var` global (without `comptime`) stays allowed and may call a function. For table-shaped values, the tuple/table literal `{ ... }` is the only literal initializer form for a comptime `Var` global, and no other table-literal syntax will be added. Struct constructors such as `Point { .x = 4 }` and array literals `[1u32, 2u32]` remain the other literal forms allowed above.

## `let` is not `Var`
`let` is like C++ `auto`: the type comes from the initializer or the first assignment. `let x;` is allowed; its type is the type of the first assignment to `x`. A read of `x` before that first assignment is `E4037` at the read span. Assignments of different types to `x` (including on different branches) are a compile error.

## Type conversions
- The language has type-conversion operators, marked `implicit` or `explicit`:

```
implicit operator u32() { ... };
explicit operator bool() { ... };
```

- An unmarked operator is implicit and gives a warning asking to mark it.
- Outside `safe`, implicit primitive conversions follow C rules: they are accepted and wrap or narrow like C (for example `u32` to `u16` keeps the low 16 bits).
- Inside `safe`, all type conversions are explicit and strict: no implicit primitive, user, or `Var` to non-`Var` conversion is allowed. Boxing a non-`Var` into a `Var` (`Var v = value;`) is construction and is allowed.

## Comparisons and operators
- `==` uses the type's `operator ==` and never converts on its own.
- `a == b == c` means `a == b` and `b == c`, with `b` evaluated once. All three pairs (`a`/`b`, `b`/`c`, `a`/`c`) must be defined. `a != b != c` is not allowed.
- `a = b = c;` is a valid compound assignment and requires `Copyable`.
- `!` works only if `operator !` is overloaded, or where a type converts implicitly to `bool` in a special context such as `if (res)`. In `safe`, write the check out, e.g. `if (res.is_ok())`.
- Enums: `x == Error::Empty` compares only the tag; `x == Error::Empty()` compares the value.

## Choices made during implementation
- A table is created by `Var::table()` (and `SendableVar::table()`). The methods are `as<T>()`, `type_name()`, `to_string()`, `is_empty()`, `is_missing()`, `is_table()`, `eq`, `operator ==`/`operator !=`, `operator.` for table keys, and `[]` for a hidden key. `Sendable` and `Copyable` are marker extensions; an empty `extension Copyable { };` can be declared when no library marker exists.
- An unmarked conversion operator acts as `implicit` and warns `W1002`. Explicit conversion is written `T(value)`; inside `safe` the user writes `u32(x)` or `bool(x)`, and for `Var` writes `x.sides.as<u32>()?`. At most one conversion step is allowed (`E4021`).
- `Var` and its C runtime box live in `libAether::TL` (`include/libAether/TL/Var.xpp` and `include/csupport.h`), not in compiler files. The interpreter uses the same boxed model and builtins so both backends give the same names, text forms and equality.
- `==` uses the type's `operator ==` and never converts (`E4025` when no operator exists). In `a == b == c`, all pairs must define `operator ==`, and the middle or intermediate operands are evaluated once into temporaries. `a != b != c` is an error (`E4022`).
- `a = b = c;` is right-associative and needs a `Copyable` middle value (`E4024`). Primitives are `Copyable`; structs declare `extend T by Copyable;`.
- `!` needs an overloaded `operator !`; an implicit `bool` conversion is used only in condition positions such as `if (res)` and `while (res)` in normal code. In `safe`, write `bool(res)` or a check method; an implicit `bool` condition in `safe` is an error (`E4021`).
- For enum structs, `x == Error::Empty` compares only the tag when either operand is a bare variant path; `x == Error::Empty()` compares the tag and payload value. `!=` uses the same rule.
- Diagnostics: `W1002` unmarked conversion operator; `E4021` bad conversion (also reused for strict `safe` primitive, user and `Var` to non-`Var` implicit rejections); `E4022` chained `!=`; `E4023` non-`Sendable` value in `SendableVar`; `E4024` chained assignment without `Copyable`; `E4025` missing `operator ==`; `R1011` failed `Var` conversion. No new error codes were added.
- Strict `safe` rejection diagnostics name the source type, the target type, and the location of the `safe` block (`the \`safe\` block at line L, column C`), or the `safe` function, struct or module name when the restriction comes from that target. For a `Var` conversion the hint is `value.as<T>()?`.
- Tests: `var_kinds_c`/`_i` (one per supported kind, type query, text, equality, user type in/out), `var_string_roundtrip_c`/`_i` (string/`String::View` round-trip through `to_string` and back), `var_convert_err_c`/`_i` (failed conversions return the exact `VarError`), `safe_var_implicit_err_c`/`_i` (strict rejection names the `safe` block), and `conv_c_rules_ok_c`/`_i` (C-rules conversion outside `safe` is accepted). Existing `var_core`, `var_lossy` and `safe_implicit_err` tests cover the older table, trap and strict primitive cases.

## Open
None. The table constructor is `Var::table()`, and the method list is the full interface named in this document.

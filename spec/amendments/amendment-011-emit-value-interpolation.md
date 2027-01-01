# Amendment 011: Value interpolation in `emit` (${...})

**Amends:** section 15 (comptime) and section 16 (macros). Where they disagree, this amendment applies. Decided by the owner on 2026-12-31.

## The hole `${ expr }`

An `emit { ... }` block, as a statement or as an expression, is a template. Text inside it is copied into the emitted code as before, with one addition: `${ expr }` is a hole.

- `expr` is any comptime expression, evaluated in the macro's own scope: its parameters, its comptime locals, comptime globals and comptime functions. It does not see the call site and never runs at runtime.
- The result of `expr` is turned into text (see below), inserted into the template text in place of the hole, and the finished text is then parsed as the code that lands at the call site. Parsing, name lookup and types of the rest of the template stay exactly as they are today: names outside holes still resolve at the call site, and macro value parameters still paste their argument text.
- A hole may sit anywhere in the text, including inside an identifier: `emit { u32 x_${i} = ${i}; };` with `i = 3` emits `u32 x_3 = 3;`. `$$` writes one literal `$`, so `$${` writes the two characters `${`. A `$` not followed by `{` is copied as written.
- Inside a hole, braces nest. The hole ends at the first `}` that closes the opening `{` at depth zero. String and character literals inside the hole are skipped as usual.
- A hole whose expression is not comptime-known is an error at the hole. A hole whose expression traps is a compile error.
- Each execution of the `emit` statement evaluates its holes again, so a hole inside a loop can give different text on each pass.
- Holes work everywhere `emit` is allowed: comptime functions, `comptime let` macros, block traits and nested emits.

```xpp
comptime let fields<N: u32>() {
    foreach i in 0..N {
        emit { u32 field_${i} = ${i}; };
    };
};
```

## Value to text

| Value | Text |
|---|---|
| integer type | decimal digits with the sign for signed types, then the type suffix for its type (`5u32`, `-3i64`); `i32` may be written bare |
| `f64` | shortest decimal form that reads back as the same value |
| `bool` | `true` or `false` |
| `c8`, `c16`, `c32` character | a character literal with the proper escapes |
| string (`c8*`, `String`, `String::View`) | a string literal with quotes and escapes |
| type | the type's written name in its scope |

Any other type is a compile error at the hole that names the type. The conversion uses the same code at compile time and in the compiler, so a comptime value and a compile-time value print the same way.

## Open

- Formatting controls inside the hole, such as a fixed width or base (`${i:x}`), are not part of this amendment.

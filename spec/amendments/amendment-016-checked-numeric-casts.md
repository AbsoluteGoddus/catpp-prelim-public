# Amendment 016: Checked numeric casts

**Amends:** section 3.3 (conversions). Where they disagree, this amendment applies.

A numeric cast has three forms. All start from the normal cast `MyType(x)`:

```xpp
u8 a = u8(x);              // checked
u8 b = u8(x)!;             // truncating
Result<u8, CastError> c = u8(x)?;   // checked, returns a Result
```

- `u8(x)` and `(u8)x` are checked. A constant that does not fit is a compile error. A runtime value that does not fit traps.
- `u8(x)!` truncates and keeps the low bits, as C does. It uses the same `!` as an unchecked index: the check is dropped on purpose.
- `u8(x)?` returns `Result<u8, CastError>`. A value that does not fit gives `Error` and does not trap. It works with `?` propagation.

Rules:

- Inside a cast, the trailing `!` and `?` belong to the cast. They are not the `Fallible` operators of amendment 013.
- The `!` and `?` forms are written only as `MyType(x)!` and `MyType(x)?`. The C-style `(MyType)x` has the checked form only.
- Float to integer follows the same three forms: checked rounds and traps on NaN or out of range, `!` truncates toward zero, `?` returns a `Result`.
- `CastError` carries the source value and the target type. Its module path belongs to the standard library.

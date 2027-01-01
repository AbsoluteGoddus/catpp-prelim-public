# Amendment 005: Result, Option and @force_parse

**Amends:** sections 3.2, 5.3 to 5.5, 8.2, 8.4, 10, 17.4 and 18.1. Where they disagree, this amendment applies.

## Result and Option

```xpp
safe {
    enum struct Result<T: type, E: type> {
        Value { T val; };
        Error { E err; };

        T& value() {
            if this == Result::Error trap("tried to extract value out of error");
            return this.val;
        };

        E& error() {
            if this == Result::Value trap("tried to extract error out of value");
            return this.err;
        };

        implicit operator bool() {
            return this == Result::Value;
        };

        explicit operator T&() where { T != E && T != bool } {
            return this.value();
        };

        explicit operator E&() where { E != T && E != bool } {
            return this.error();
        };
    };

    enum struct Option<T: type> {
        Value { T val; };
        Empty { };

        T& value() {
            if this == Option::Empty trap("tried to extract value out of empty Option");
            return this.val;
        };

        implicit operator bool() {
            return this == Option::Value;
        };

        explicit operator T&() where { T != bool } {
            return this.value();
        };
    };
};
```

## Supporting rules

- An `enum struct` may have methods and operators.
- After an `if` that always leaves when a value is a given variant, the value is known not to be that variant.
- Where a value is known to be one variant, that variant's fields are accessed directly, without `as`.
- This amendment depends on amendment 006 (`where` on members), 007 (`this` is a reference), 008 (`safe` blocks around declarations) and 009 (inline `if`).
- Extraction returns a reference. Taking an owning value out needs `copy` or `move` under the usual ownership rules.
- A reference to a reference is one reference: when `T` is already a reference, `T&` is the same reference type, as in C++.
- A condition must be a `bool`, or a type that declares `implicit operator bool`. That conversion gives a `bool` and does not chain into further conversions.
- For `Option<bool>` or `Result<bool, E>`, a condition tests whether there is a value, not what the value is.

## Names

- The variants are `Value` and `Error` for `Result`, and `Value` and `Empty` for `Option`.
- `Value(x)` and `Error(e)` replace the `Ok(x)` and `Err(e)` shorthand.
- `Option` is the optional-member type, and is what an iterator's `next()` returns.

## @force_parse

`@force_parse: true;` turns off lazy parsing for a module. It is recursive: every child is parsed in full, regardless of whether anything reaches it.

## Open

- How `x?`, `x!` and `x?!` connect to these types, and whether a user type can support them.

# Enums

Design, 2026-12-24. Not a description of what Cat++ implements.

**Rule for implementers:** build only what is written here. Ask about anything under "Open".

## Shared members
- An `enum class` may have fields and functions shared by all variants, usable on any value of the enum.
- A variant may override a shared function and must mark it `override`.

```
enum class Container {
    u32 id;
    u32 capacity() { ... };
    t1 { u32 a; };
    t2 { f32 b; };
};
```

## Value tags
- A member declared with `tag`, e.g. `tag f32 val;`, decides the variant. Variants state conditions on it, written with `==`, `<`, `>` and so on, never `=`.
- The tag is read like a normal member and is fixed after construction: writing it is a compile error (`E4030`) in shared analysis before either backend runs.
- A condition may use only the tag value. For more data, make the tag a custom struct and overload its operators.
- A `default: { ... };` variant takes every other value. It is required when the compiler cannot prove the variants cover everything.
- Overlapping conditions are a compile error when the compiler can prove the overlap. Otherwise construction traps if more than one matches.
- There is no `Circle = "circle"` form for custom tags: the tag would be unnamed, untyped and unreadable. Use `tag`:

```
enum struct Shape {
    tag str name;
    Circle { name == "circle"; f32 r; };
    Rect   { name == "rect"; f32 w; f32 h; };
    default: { };
};
```

## Comparing
- `x == Error::Empty` compares only the variant; `x == Error::Empty()` compares the value.
- The variant name is not language syntax. It comes from an ordinary comptime function, `libAether::utils::comptime::nameof(Enum::Variant)`, which folds to the variant name at compile time as a string.

## Open
- Exact syntax of variant conditions.

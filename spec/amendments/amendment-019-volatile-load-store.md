# Amendment 019: Volatile load and store functions

**Amends:** section 19.2 (hardware and layout). Where they disagree, this amendment applies.

`volatile_load` and `volatile_store` are ordinary-looking free functions, not qualifiers on types or variables:

```xpp
u32 x = 10u32;
u32* p = &x;
u32 v = volatile_load(p);
volatile_store(p, 42u32);
```

Rules:

- `volatile_load(ptr)` requires one pointer argument. It reads the value through a volatile access and returns it. The result type is the pointed-to type.
- `volatile_store(ptr, value)` requires a pointer and a value. It writes the value through a volatile access. It has no result value.
- Both functions are available without a declaration, like `sizeof` and `move`. No `volatile` type qualifier syntax is added to the language.
- A null pointer argument traps with the ordinary null pointer dereference error in the interpreter; a backend performs the access as written.

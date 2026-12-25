# run_generic_ptr_sizeof

Checks generic type arguments that are unqualified local types of another module.

The generic helpers use `T*` in an enum struct variant and in function return
types, `sizeof(T)` and `alignof(T)` in a generic body, and a caller passes
`Item` (declared in module `mod`) as the type argument from inside `mod`.

Command: `-g AetherC --run`.

Expected: exit code 42 (the result of `p->a + p->b`; the `sizeof` check also
passes: `sizeof(Item) * 2 + alignof(Item) == 20`).

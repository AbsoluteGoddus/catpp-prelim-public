# ast_generic_enum_struct

Checks that the parser accepts generic enum struct paths: construction
`Result<u32, AllocError>::Success { .val = v }` and switch labels
`Result<u32, AllocError>::Success:`.

Input: `ast_generic_enum_struct.xpp` with a generic `enum struct` and a function
that builds a value and one that switches on it.

Command: `--emit ast`.

Expected: exit code 0 and the AST dump in `expected/files/` (human view).

# interp_extern_c

Checks the interpreter with `extern("C")`.
The function with a body is a normal X++ function. The bodyless `strlen`
predeclaration calls the interpreter builtin for the C function.

Command: `--interp`.

Expected: exit code 0.

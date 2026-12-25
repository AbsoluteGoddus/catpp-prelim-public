# run_extern_c_define

Checks that an `extern("C")` function with a body keeps its exact C name.
The C helper `call_add2` calls `add2`, so the link finds the unmangled symbol.
`call_add2` is pulled in by an `extern("C")` predeclaration.

Command: `-g AetherC --run`.

Expected: exit code 0.

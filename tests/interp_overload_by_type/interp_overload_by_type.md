# interp_overload_by_type

Checks type-based overload selection in the interpreter.

Input: `pick(i32)` returns 1, `pick(f64)` returns 2. `main` calls
`pick(7)` (i32), `pick(y)` (f64) and `pick(2.5)` (f64).

Command: `--interp`.

Expected: exit code `1*100 + 2*10 + 2 = 122`.

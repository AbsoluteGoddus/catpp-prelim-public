# ct_runtime_callee_c

A comptime function calls a plain runtime function. The callee runs at compile
time in the interpreter and the folded value is used in the program.

Command: `-g AetherC --run`. Expected: exit code 0, stdout `13`.

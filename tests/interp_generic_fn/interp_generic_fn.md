# interp_generic_fn

Checks generic functions in the interpreter: a type parameter (`identity<i32>`) and a value parameter (`plus_n<3>`).

Command: `--interp`.

Expected: `identity<i32>(7) * 10 + plus_n<3>(4)` = 77, exit code 77.

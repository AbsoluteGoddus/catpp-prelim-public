# interp_overload_width

Checks that the interpreter uses integer width and signedness to pick overloads: `i32` vs `i64` and `u32` vs `u64`.

Command: `--interp`.

Expected: pick(i32)=1, pick(i64)=2, q(u32)=3, q(u64)=4; 1*10 + 2 + 3*2 + 4 = 22, exit code 22.

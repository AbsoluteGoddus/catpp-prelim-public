# ternary_arm_type_err_i

Checks that ternary arms with different types (`i32` and `u32`) are rejected
in the interpreter, and that the error points at the else arm (`2u32`).

Expected: exit code 1 with E4014 at the second arm span.

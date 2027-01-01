# ternary_cond_bool_err_i

Checks that a non-bool ternary condition (`7`) is rejected in the interpreter
instead of using a C-style truth test.

Expected: exit code 1 with E4014 at the condition span.

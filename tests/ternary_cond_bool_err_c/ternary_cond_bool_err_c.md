# ternary_cond_bool_err_c

Checks that a non-bool ternary condition (`7`) is rejected through AetherC
instead of using a C-style truth test.

Expected: exit code 1 with E4014 at the condition span.

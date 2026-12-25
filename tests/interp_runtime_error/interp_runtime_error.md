# interp_runtime_error

Checks that an interpreter runtime error prints a runtime diagnostic and exits 1.

Input: division by zero.

Expected: exit code 1, stderr has `runtime error[R1002]: division by zero`.

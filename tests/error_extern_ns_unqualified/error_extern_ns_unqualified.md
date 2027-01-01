# error_extern_ns_unqualified

Checks that an `extern("C") namespace` function cannot be called
unqualified from outside its namespace.

Command: `check --emit c -o tests/error_extern_ns_unqualified/out.c`.

Expected: exit code 1 (analysis or generation error).

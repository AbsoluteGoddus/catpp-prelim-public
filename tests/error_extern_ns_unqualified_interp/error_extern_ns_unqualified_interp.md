# error_extern_ns_unqualified_interp

Checks that the interpreter does not resolve an `extern("C") namespace`
function called unqualified from outside its namespace.

Command: `run`.

Expected: exit code 1 (runtime unknown function error).

# interp_operator_ops

Interpreter end-to-end test for `operator.` and `operator->`, with the same
program and checks as `run_operator_ops`: visible members win, missing members
read and write through `operator.`, fallback chains reach struct fields and
methods, `operator->` chains two levels to a pointer, and direct method-call
fallback works. The program exits 0 when every check passes.

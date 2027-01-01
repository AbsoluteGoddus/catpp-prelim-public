# interp_operator_ext

Interpreter test for `operator.` and `operator->` declared in a `defined`
section of an extension and applied with `extend Box by BoxOps;`. It runs the
same checks as `run_operator_ext` and exits 0 when every check passes.

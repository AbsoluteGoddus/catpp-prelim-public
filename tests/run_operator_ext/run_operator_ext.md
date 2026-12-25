# run_operator_ext

AetherC test for declaring `operator.` and `operator->` in an `extension` with
`define:` and applying it with `extend Box by BoxOps;`. The program checks
visible-member priority, fallback reads/writes, arrow chaining, and method calls,
and exits 0 when every check passes.

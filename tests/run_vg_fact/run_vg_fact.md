# run_vg_fact

Checks value-generic `if` folding: `fact<5>()` must fold the `if N == 0`
condition per instance and return 120. Without folding, code generation
would not stop.

Command: `run --backend c`.

Expected: exit code 120.

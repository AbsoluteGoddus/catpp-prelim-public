# run_operator_var_dot

AetherC end-to-end test for `operator.` on `Var` tables. It sets and gets table
keys through dot access, calls `is_table` and `type_name`, and reaches keys
that hide visible member names (`type_name`, `is_table`, `id`) through `[]`.
It prints `var dot ok` and exits 0.

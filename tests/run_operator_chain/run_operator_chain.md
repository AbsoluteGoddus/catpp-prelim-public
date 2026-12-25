# run_operator_chain

AetherC end-to-end test for nested and chained operator use. Covers chained
member `+`, precedence with a member `*` and a free `*` (i32 on the left and V
on both sides), comparisons derived from `==` and `<` on chained operands,
indexing with `[]`, compound assignment through `[]`, the call operator `()`
nested inside other operator expressions, the right-associative `=>` in
member and free forms, a member operator that wins against a free operator for
the same operands, a user literal suffix operator `operator "ms"` used in
chains with free `+` and `==`, and the builtin suffix `10u64` that pins the
type instead of using the smallest fitting type. The program exits 0 when
every check passes.

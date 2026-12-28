# run_operator_literals_b7

AetherC end-to-end test for literal suffixes: builtin `10u64` and `1.5f32`,
and a user template suffix operator `operator "ms"<T: type>(T num)` used as
`10ms`. It prints `literals ok` and exits 0.

# proc_operator_overload_ambig

Human view: the literal `2` fits both `i32` and `i64` at the same cost, so
`a + 2` ties between the two member overloads. The compiler reports E4014 as
ambiguous with a hint. Exit code 1.

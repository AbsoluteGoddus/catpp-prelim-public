# run_operator_fatarrow_lambda

AetherC end-to-end test for `operator=>` and lambdas. It checks member and free
`operator=>`, right associativity, and that `(x) => { ... }` and capture-list
lambdas still work. It prints `fatarrow lambda ok` and exits 0.

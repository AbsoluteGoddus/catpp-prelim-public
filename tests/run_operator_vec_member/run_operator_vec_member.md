# run_operator_vec_member

AetherC end-to-end test for member operator overloading and derived
comparisons. `Vec` declares `operator+`, `operator==` and `operator<` with
positional struct initializers and bare field names. The program checks
addition, `==`, derived `!=` from `==`, and derived `>`, `<=`, `>=` from `<`.
It prints `vec member ok` and exits 0.

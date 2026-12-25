# run_operator_ops

AetherC end-to-end test for `operator.` and `operator->`: a visible field and
visible method win over `operator.`; a missing member reads and writes through
the reference returned by `operator.`; chained fallback reaches a struct field
and method call; `operator->` chains through two levels to a real pointer;
direct method-call fallback through `operator.` calls a method on the referenced
proxy. The program exits 0 when every check passes.

# proc_operator_suffix_ambig

Human view: two `operator"m"` functions (a template and a plain function)
both accept the literal `10` at the same cost. The compiler reports E4015 as
ambiguous with a hint. Exit code 1.

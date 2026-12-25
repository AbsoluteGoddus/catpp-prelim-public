# proc_operator_overload_noderive

Human view: `P <= P` is not declared, and it cannot be derived because no
`operator<` exists (the `>`-family derives from `<`). E4014 names the written
operator and the missing base operator. Exit code 1.

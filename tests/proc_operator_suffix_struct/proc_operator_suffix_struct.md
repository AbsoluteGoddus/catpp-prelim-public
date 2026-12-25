# proc_operator_suffix_struct

Human view: a literal suffix operator declared inside a struct is invalid.
Suffix operators must be free functions at module scope; the compiler
reports E4016 at the declaration. Exit code 1.

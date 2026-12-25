# proc_operator_suffix_unknown

Human view: `10zz` is one suffixed-literal token with an unknown suffix. The
compiler reports E4015 with the suffix text and a hint instead of parsing a
number and an identifier. Exit code 1.

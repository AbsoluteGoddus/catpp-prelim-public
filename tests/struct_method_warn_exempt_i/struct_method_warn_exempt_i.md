# struct_method_warn_exempt_i

Constructors, destructors, copy constructors and operators inside a struct do not warn with W1005. A plain method still warns.

Command: `run --interp --format agent`.

Expected: exit code 0, one W1005 warning for `plain`.

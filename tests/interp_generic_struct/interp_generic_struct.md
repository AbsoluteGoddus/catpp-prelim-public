# interp_generic_struct

Checks a generic struct in the interpreter: a field and method through `Box<i32>`, and a pointer field through `Wrap<i32>`.

Command: `--interp`.

Expected: 40 + 7 + 5 - 40 = 12, exit code 12.

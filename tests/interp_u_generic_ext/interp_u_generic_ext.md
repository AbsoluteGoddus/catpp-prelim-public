# interp_u_generic_ext

Checks extension methods on a generic struct target in the interpreter.

Input: `Box<T>` with an extension that provides `twice()` and a generic
extension method `add_typed<T2>(x)`; `extend Box by Extra;`. `main` creates a
`Box<i32>` with value 21 and returns `twice() + add_typed<i32>(10)`.

Command: `--interp`.

Expected: exit code 73 (42 + 31).

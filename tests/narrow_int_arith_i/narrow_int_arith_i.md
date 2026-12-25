Narrow integer arithmetic keeps its type in the interpreter.

Checks `u8`, `u16`, `i8` and `i16` with `+`, `-`, `*`, `/`, `%`,
bitwise operators, comparisons and unary `~`. Untyped literals next to a
typed operand take that operand's type when the value fits; larger literals
stay untruncated. The program exits 0 when every result wraps like X++ says.

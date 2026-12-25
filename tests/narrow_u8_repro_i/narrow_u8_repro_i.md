Repro for narrow `u8` arithmetic in the interpreter.

`0u8 - 1` must be `u8` 255. The store and the `if` comparison both wrap
to `u8`, so the check is false and the program exits 0.

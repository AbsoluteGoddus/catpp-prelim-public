# interp_u_using

Checks `using ns;` inside a block in the interpreter.

Input: `namespace ns { pub i32 helper(i32 x) { return x + 1; }; };` and `main`
that does `using ns;` then calls `helper(41)`.

Command: `--interp`.

Expected: exit code 42.

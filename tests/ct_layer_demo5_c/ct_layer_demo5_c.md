# ct_layer_demo5_c

Same as demo5: comptime layers (announce_2 in layer 1 before announce in layer 0),
local comptime declaration `comptime u32 answer = fib(20);` and struct comptime value
`Point corner(5)`. Compile-time printf prints `[comptime] ...` before the runtime output.

Command: `-g AetherC --run`. Expected: exit code 0.

# ct_local_c

Local comptime declarations `comptime u32 answer = fib(20);` and
`comptime i32 K = 3;` are folded and usable in normal code (AetherC). Expected: exit code 14.

# ct_local_loop_once_i

A local comptime declaration inside a loop is evaluated once at compile time,
not once per iteration: `tick()` prints one `[comptime] tick` line and the loop
adds 2 three times. AetherC and interpreter agree. Expected: exit 6.

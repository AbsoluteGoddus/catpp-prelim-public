# interp_speed_comptime_i

Measures one million arithmetic loop iterations in a comptime function: 100
outer iterations times 10,000 inner iterations. The comptime step limit is
100,000 per loop, so the benchmark uses nested loops.

Expected: exit code 16.

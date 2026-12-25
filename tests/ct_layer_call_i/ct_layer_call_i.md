# ct_layer_call_i

Layers order execution and gate values, not symbols. A `comptime(1)` function
may call a `comptime(0)` function, and a `comptime(0)` function may call a
`comptime(1)` function. AetherC and interpreter agree. Expected: exit 0.

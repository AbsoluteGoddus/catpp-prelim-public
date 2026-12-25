# ct_layer_three_c

Three comptime layers with globals and calls. Higher layers run first (2, then 1,
then 0), then runtime output. AetherC and interpreter agree. Expected: exit 0.

# ct_layer_zero_c

Explicit layer 0 only: both comptime globals use layer `(0)` and the second reads
the first. AetherC and interpreter agree. Expected: exit 10.

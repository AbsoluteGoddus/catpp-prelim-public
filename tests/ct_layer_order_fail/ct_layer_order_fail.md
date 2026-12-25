# ct_layer_order_fail

A comptime declaration in layer 1 reads `LATE` from layer 0. Layer 0 runs
later than layer 1, so this is E4004 with a clear message, exit 1.

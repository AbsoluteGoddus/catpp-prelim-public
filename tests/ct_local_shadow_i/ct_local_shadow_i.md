# ct_local_shadow_i

A local comptime declaration shadows a comptime global. Inside the block `K` is
7; after the block it is the global value 5. AetherC and interpreter agree.
Expected: exit 0.

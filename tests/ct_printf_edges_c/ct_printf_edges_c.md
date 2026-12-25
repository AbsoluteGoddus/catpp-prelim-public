# ct_printf_edges_c

Defined edge results for comptime printf. Extra arguments are ignored (`v=5`).
An unknown specifier `%q` prints as `%q`, and a trailing `%` is dropped
(`v=%q end`). AetherC and interpreter agree. Expected: exit 0.

# ct_printf_formats_i

Comptime printf with `%s`, `%u`, `%d`, `%i`, `%x`, `%c` and `%%`. The comptime
line has the `[comptime] ` prefix and comes before runtime output. `%x` uses the
Catpp `0x` prefix. AetherC and interpreter agree. Expected: exit 0.

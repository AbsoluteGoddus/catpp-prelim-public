# ct_printf_few_c

Comptime printf with too few arguments is an error: E4004 `comptime evaluation
failed for` at the call site. The partial prefix `[comptime] ` goes to stdout.
AetherC and interpreter agree. Expected: exit 1.

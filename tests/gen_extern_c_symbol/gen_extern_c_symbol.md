# gen_extern_c_symbol

Checks that AetherC emits the exact X++ name `add2` for an `extern("C")`
function with a body, with no module prefix.

Expected: the generated C matches `expected/files/out.c`.

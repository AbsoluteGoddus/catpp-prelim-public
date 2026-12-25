Old `u32` repro with no blank lines in `main`, compiled by AetherC.

The generated C must use `uint32_t` for `sizeof(u32)` and `0u32` and keep
the arithmetic in `u32`. It must equal the blank-line version except for
the module name.

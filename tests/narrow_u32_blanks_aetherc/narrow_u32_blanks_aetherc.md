Old `u32` repro with blank lines in `main`, compiled by AetherC.

The generated C must use `uint32_t` for `sizeof(u32)` and `0u32` and keep
the arithmetic in `u32`. The golden file must match the compact copy
except for the module name.

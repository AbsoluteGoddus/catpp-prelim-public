# conv_c_rules_ok_i

Interpreter check that outside `safe` implicit primitive conversions follow C
rules: `u32` to `u16` narrows (wraps) and widens back without a diagnostic or
error.

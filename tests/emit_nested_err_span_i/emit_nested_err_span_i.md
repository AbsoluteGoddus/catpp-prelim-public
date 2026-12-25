# emit_nested_err_span_i

A syntax error inside an inner emitted code reaches the outer call site span
(`wrap()`), not the `emit` source line, in human diagnostics. AetherC and
interpreter agree. Expected: exit 1.

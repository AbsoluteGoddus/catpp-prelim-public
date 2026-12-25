# run_tl_linear_queue

Tests `libAether::TL::LinearQueue<T>` with AetherC: init, reserve, push, pop,
peek, wrap-around, growth, empty error returns, and clear. Prints
`linear queue ok`, exit code 0.

The library file declares `@static_root: true` in module `libAether`, so its
root module is `libAether` and the test names it as `libAether::TL`.

# run_tl_stack

Tests `libAether::TL::Stack<T>` with AetherC: init, reserve, push, pop, peek,
growth, empty error returns, and clear. Prints `stack ok`, exit code 0.

The library file declares `@static_root: true` in module `libAether`, so its
root module is `libAether` and the test names it as `libAether::TL`.

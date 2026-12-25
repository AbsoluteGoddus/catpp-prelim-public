# run_tl_continuous_array

Tests `libAether::TL::ContinuousArray<T>` with AetherC: init, reserve, push,
pop, get, set, growth, empty and out-of-range error returns, and clear. Prints
`continuous array ok`, exit code 0.

The library file declares `@static_root: true` in module `libAether`, so its
root module is `libAether` and the test names it as `libAether::TL`.

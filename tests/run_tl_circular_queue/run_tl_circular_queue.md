# run_tl_circular_queue

Tests `libAether::TL::CircularQueue<T>` with AetherC: init, reserve, push,
pop, peek, wrap-around, full and empty error returns, clear, and reserve with
items. Prints `circular queue ok`, exit code 0.

The library file declares `@static_root: true` in module `libAether`, so its
root module is `libAether` and the test names it as `libAether::TL`.

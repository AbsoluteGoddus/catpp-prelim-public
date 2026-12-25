# run_tl_linked_list

Tests `libAether::TL::LinkedList<T>` with AetherC: init, push_back,
push_front, pop_front, pop_back, peek_front, peek_back, get, len, clear,
empty and out-of-range error returns. Prints `linked list ok`, exit code 0.

The library file declares `@static_root: true` in module `libAether`, so its
root module is `libAether` and the test names it as `libAether::TL`.

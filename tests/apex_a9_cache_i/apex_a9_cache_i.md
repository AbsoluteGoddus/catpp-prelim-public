# apex_a9_cache_i

Compiled APEX programs are cached per comptime function and invalidated when a
pattern registers (interpreter). `apex_cache_stats()` reports hits, misses,
compiles, entries and the pattern version.

# gen_u_cross_module_generic

Checks that AetherC resolves a generic function and a generic struct declared in
an included file, through the shared processing result.

Input: `helper.xpp` declares `identity<T>`, `Pair<T>` and `pair_get<T>`;
the main file includes it and calls them with `helper::` paths.

Command: `-g AetherC --run`.

Expected: exit code 0.

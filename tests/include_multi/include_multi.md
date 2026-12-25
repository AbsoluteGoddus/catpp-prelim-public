# include_multi

Checks that `@static_include` loads another file as its own module (`helper::add`).

Input: `include_multi.xpp` includes `helper.xpp` and returns `helper::add(2, 3) + 2`.

Command: `-g AetherC --run`.

Expected: exit code 7.

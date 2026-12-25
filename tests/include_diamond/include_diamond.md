# include_diamond

Checks that a file included twice (diamond: main includes b and c, both include d) is loaded once and shared by both modules.

Input: `b::bv()` returns `d::base() + 1` (2), `c::cv()` returns `d::base() * 5` (5); main returns 2 + 5.

Command: `-g AetherC --run`.

Expected: exit code 7.

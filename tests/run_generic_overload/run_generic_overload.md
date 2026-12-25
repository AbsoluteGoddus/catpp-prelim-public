# run_generic_overload

Checks explicit generic overload selection by type/value argument kind and
runtime literal fit, plus generic member pointers with an expected signature.

Command: `-g AetherC --run`.

Expected: `pick<u32>` is 10, `pick<7>` is 20, `pick` is 30; `run<u64>` picks
the u32 or u64 overload; generic bound and unbound member pointers call the
selected overload; exit code 0.

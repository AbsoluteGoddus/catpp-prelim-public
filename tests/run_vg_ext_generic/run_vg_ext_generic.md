# run_vg_ext_generic

Checks extension methods on a generic target type: `extend Box by Extra;`
with a defined method that reads the instance field and a generic extension
method with its own type parameter. Calls `b.doubled()` and `b.conv<i64>(5)`.

Command: `-g AetherC --run`.

Expected: exit code 22.

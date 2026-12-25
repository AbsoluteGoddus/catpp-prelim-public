# include_nested_dir

Checks that an `@static_include` path in a subdirectory is resolved relative to the including file and that the module name comes from the file stem (`util`).

Input: `sub/util.xpp` defines `twice`; main returns `util::twice(21)`.

Command: `-g AetherC --run`.

Expected: exit code 42.

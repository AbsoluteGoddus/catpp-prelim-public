# print_router

Checks that a call to `libAether::v0::print::print` is lowered by AetherC to C `printf`.

Input: a program that calls `print("hello %d\n", 42)`.

Command: `-g AetherC --run`.

Expected: stdout `hello 42`, exit code 0.

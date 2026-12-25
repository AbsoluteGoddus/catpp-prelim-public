# interp_multi_file

Checks that interpreter mode runs files loaded by `@static_include`.

Input: main includes helper.xpp and calls `helper::add`.

Expected: stdout `sum=9`, exit code 9.

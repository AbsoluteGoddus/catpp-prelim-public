# run_extern_c_pull

Checks that `extern("C")` pulls C functions in without name mangling.
`strlen` uses the prefix predeclaration form; `printf` uses an `extern("C")` block.

Command: `-g AetherC --run`.

Expected: stdout `len=3`, exit code 0.

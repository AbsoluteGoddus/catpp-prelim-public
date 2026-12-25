# run_args_str_aetherc

Checks `i32 main(str[] args)` in AetherC. The wrapper builds a `str[]`
array-view from `argc`/`argv`.

Command: `-g AetherC --run -- one two`.

Expected: stdout `len=3`, `a1=one`, `a2=two:3`; exit code 0.

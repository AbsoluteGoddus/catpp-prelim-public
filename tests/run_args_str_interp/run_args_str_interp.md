# run_args_str_interp

Checks `i32 main(str[] args)` in the interpreter. The interpreter passes
the same `str[]` view array built from `argc`/`argv`.

Command: `interpreter -- one two`.

Expected: stdout `len=3`, `a1=one`, `a2=two:3`; exit code 0.

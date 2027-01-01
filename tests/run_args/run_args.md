# run_args

Checks that `run --backend c -- a b` passes the program arguments to
`main(i32 argc, c8** argv)`: the program prints `argc=3` and returns 3.

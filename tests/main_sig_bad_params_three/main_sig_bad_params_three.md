# main_sig_bad_params_three

Checks that analysis rejects `i32 main(str[] args, i32 extra)` as an
unsupported parameter shape.

Expected: exit code 1.

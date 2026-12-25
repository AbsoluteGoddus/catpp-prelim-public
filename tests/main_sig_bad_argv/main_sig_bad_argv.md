# main_sig_bad_argv

Checks that analysis rejects `i32 main(c8** argv)` without the leading
`i32 argc` parameter.

Expected: exit code 1.

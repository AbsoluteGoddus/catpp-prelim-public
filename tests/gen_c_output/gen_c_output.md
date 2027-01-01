# gen_c_output

Checks that `catpp check --emit c -o <file>` writes the generated C text to the
given output file (not the default `<stem>.c`), with exit code 0, and that
the C output is stable.

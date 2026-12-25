# interp_extern_c_namespace

Checks that the interpreter resolves qualified and in-namespace unqualified
calls for an `extern("C") namespace` declaration and definition.

Command: `--interp`.

Expected: stdout `abs=7 use=5`, exit code 0.

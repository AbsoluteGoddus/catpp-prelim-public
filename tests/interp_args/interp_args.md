# interp_args

Checks program arguments after `--` in interpreter mode.

Input: main prints argc and argv[1].

Command: `interpreter -- hello`.

Expected: stdout `argc=2 arg1=hello`, exit code 0.

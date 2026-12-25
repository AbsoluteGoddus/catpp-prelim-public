# run_extern_c_namespace

Checks `extern("C") namespace calc` declarations and definitions. The C
symbols stay flat (`abs`, `use_abs`), qualified calls from another module
resolve, and unqualified calls inside the namespace resolve.

Command: `-g AetherC --run`.

Expected: stdout `abs=7 use=5`, exit code 0.

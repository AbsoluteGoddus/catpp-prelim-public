# run_calculator_err

Builds and runs the calculator with AetherC on a bad expression.
The calculator reads one expression from standard input and reports invalid input.

Command: `-g AetherC --run`.

Input: `1/0`.

Expected: stdout `> Error: invalid expression`, exit code 2.

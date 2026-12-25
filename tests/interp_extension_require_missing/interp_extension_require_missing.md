# interp_extension_require_missing

Checks that a missing extension `require` method is reported as a compile error.

Input: `extend S by Need;` but `S` has no method `must()`.

Command: `--interp`.

Expected: `error[E4002]` about the unmet extension requirement, exit code 1.
(The processing pass checks this before the interpreter runs.)

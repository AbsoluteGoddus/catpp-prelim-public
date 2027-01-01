# include_missing

Checks the error when an `@static_include` file does not exist.

Input: a file that includes `nope.xpp`.

Command: `--emit tokens`.

Expected: exit code 1, stderr has `error[E3003]` pointing at the attribute, no output file.

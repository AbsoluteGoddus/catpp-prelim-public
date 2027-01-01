# include_dump

Checks that the token dump lists every loaded file in load order: the main file first, then each included file, each with its own header.

Input: `include_dump.xpp` includes `helper.xpp`.

Command: `--emit tokens -o tests/include_dump/out.tokens.txt`.

Expected: `out.tokens.txt` has a `# catpp tokens v1 file=...` header for the main file and one for `helper.xpp`.

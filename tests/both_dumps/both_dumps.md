# both_dumps

Checks that `catpp check --emit ast --emit tokens` without `-o` writes two files next to the
input: `<stem>.tokens.txt` and `<stem>.ast.txt`, both with exit code 0.

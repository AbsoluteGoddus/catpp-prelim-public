# error_bad_escape

Checks that an unknown escape sequence (`\q`) in a string literal is reported
as E1005 with a help line, and that `--dToken` exits with code 1.

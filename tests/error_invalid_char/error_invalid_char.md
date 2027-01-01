# error_invalid_char

Checks that an invalid character (`$`) is reported as E1001 with its span,
that parsing still continues, and that `--emit tokens` exits with code 1 without
writing a dump.

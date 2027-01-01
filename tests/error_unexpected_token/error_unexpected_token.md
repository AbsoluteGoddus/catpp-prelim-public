# error_unexpected_token

Checks that a missing expression after `return +` is reported as E2007 at the
semicolon, and that `--emit ast` exits with code 1 without writing a dump.

# error_invalid_decl

Checks that a malformed declaration (a `struct` without a name) is rejected
with E2006, and that `--emit ast` exits with code 1.

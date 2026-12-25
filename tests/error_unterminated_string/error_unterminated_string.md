# error_unterminated_string

Checks that an unterminated string literal is reported as E1003, followed by
the parser errors at end of file, and that `--dToken` exits with code 1
without writing a dump.

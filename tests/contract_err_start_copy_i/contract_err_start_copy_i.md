# Start copies are readable in `end` and `err` clauses

A function returns a `Result` with a `start` copy `before`. The `end` clause
checks `#res` with `before` only on success. The `err` clause checks `before`
on an explicit `Error` return and on an error propagated with `?`. The program
fails with a trap if a clause runs at the wrong time.

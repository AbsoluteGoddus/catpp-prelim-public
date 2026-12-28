# `#res` in an `err` clause is the error value

In `err`, `#res` is the error value. A start copy is readable in the same
clause. The test checks an explicit `Error` return and an error forwarded by
`?`; both backends must pass with exit 0.

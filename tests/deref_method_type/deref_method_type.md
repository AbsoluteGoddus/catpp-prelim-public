# deref_method_type

Checks that method calls through a dereferenced pointer `(*p).get()` and through
an address expression `(&b)->get()` resolve and run.

`main` sets `v` to 21, adds the two calls, and returns 42.

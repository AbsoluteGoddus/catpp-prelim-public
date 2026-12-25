# proc_operator_noptr

Human view: an `operator->` chain stops at `Inner`, which has no `operator->`.
The compiler reports E4007 that the chain does not reach a pointer and exits 1.

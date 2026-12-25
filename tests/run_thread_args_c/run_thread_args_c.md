# run_thread_args_c

Checks libAether::async::thread_create with 0, 1, 2, 3, 4, 5 and 6 entry
arguments on real threads. Each thread returns the sum of its arguments and
wait() returns the result.

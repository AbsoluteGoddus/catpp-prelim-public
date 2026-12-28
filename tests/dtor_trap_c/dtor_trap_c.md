# A trap runs no destructors

A guard is live when a safe block adds 250u8 and 10u8 and traps. The guard
destructor prints `D1` when it runs; stdout must stay empty and the process
must exit with code 1. This proves no cleanup runs on a trap. Both backends
must match.

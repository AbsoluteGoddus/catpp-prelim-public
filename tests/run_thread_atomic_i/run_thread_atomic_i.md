# run_thread_atomic_i

Checks interpreter libAether::async::AtomicI32 and AtomicI64 load, store and add in
the deferred thread model: two threads atomically increment shared counters
and the totals are exact.

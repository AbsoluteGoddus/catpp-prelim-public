# run_thread_mutex_i

Checks interpreter libAether::async::Mutex lock and unlock in the deferred thread
model: two threads add to a shared counter under the mutex and the total is
exact.

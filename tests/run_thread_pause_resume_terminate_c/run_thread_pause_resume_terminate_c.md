# run_thread_pause_resume_terminate_c

Checks AetherC libAether::async::Thread pause, resume and terminate: pause before
launch does not block after resume, terminate before launch skips the entry,
and a running loop thread pauses at a checkpoint until resumed.

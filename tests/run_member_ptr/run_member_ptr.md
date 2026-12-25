# run_member_ptr

Runs bound and unbound member function pointers, a null bound pointer check, and an unbound call.

Command: `-g AetherC --run`.

Expected: `f(5)` is 15, `g->(c, 7)` is 17, `none == null` is true; exit code 0.

# Destructor order on return

A function with guards 1 and 2 returns 7. The return value is kept and the
guards run in reverse order, so the counter becomes 21. Both backends must
return 0.

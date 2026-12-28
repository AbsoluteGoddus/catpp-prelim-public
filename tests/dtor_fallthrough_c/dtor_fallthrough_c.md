# Destructor fallthrough order

Two nested blocks declare guards 1, 2, 3. The destructors must run on block
exit in reverse declaration order: 3, 2, then outer 1. The counter becomes
321. Both backends must return 0.

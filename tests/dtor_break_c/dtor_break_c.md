# Destructor order on break

An outer guard 9 stays live across a loop. In the loop, guards 1 and 2 are
live when `break` runs. The break branch must destroy 2 then 1; the outer
guard 9 is destroyed when the function falls off its end. The counter becomes
219. Both backends must return 0.

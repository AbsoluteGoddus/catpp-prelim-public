# Destructor order on ? propagation

An inner block holds guard 2 inside outer guard 1. A failed Result in `?`
leaves the function, so guards run 2 then 1 and the counter becomes 21. Both
backends must return 0.

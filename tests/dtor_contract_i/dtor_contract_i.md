# Destructor order on contract return

A function with an end clause returns 7 while guards 1 and 2 are live. The end
clause runs, then the guards run in reverse order: 2 then 1. The counter
becomes 21. Both backends must return 0.

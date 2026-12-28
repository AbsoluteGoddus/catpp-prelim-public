# Destructor order on reassignment

Guard 1 is live and guard 2 is assigned over it. The old value must be
destroyed before the new one is stored, so the counter records 1 first. The
new guard is destroyed at scope exit and records 2. The counter becomes 12.
Both backends must return 0.

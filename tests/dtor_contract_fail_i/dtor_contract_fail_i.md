# A failed contract clause runs no destructors

A guard is live when an end clause fails and traps. The guard destructor
prints `D7` when it runs; stdout must stay empty and the process must exit
with code 1. This proves no cleanup runs when a contract trap fires. Both
backends must match.

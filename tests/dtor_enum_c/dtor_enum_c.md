# Destructor order for an enum variant

An enum class variant owns a counter and has a destructor. On block exit the
variant destructor doubles the counter from 2 to 4. Both backends must return
0.

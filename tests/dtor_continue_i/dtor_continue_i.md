# Destructor order on continue

Each of two loop iterations declares guards 1 and 2 and then continues. The
continue branch must destroy 2 then 1 before the next iteration. After two
iterations the counter is 2121. Both backends must return 0.

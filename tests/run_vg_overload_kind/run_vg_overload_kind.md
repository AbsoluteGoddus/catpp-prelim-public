# run_vg_overload_kind

Checks overload selection: generic templates are filtered by comptime
argument kind (type vs integer value) and runtime arity. The non-generic
`choose_kind` wins when no `<...>` is written.

Command: `-g AetherC --run`.

Expected: exit code 23.

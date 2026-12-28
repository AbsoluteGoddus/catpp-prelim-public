# var_string_roundtrip_i

Interpreter check of string and `String::View` round-trip through `Var::to_string` and
back with `str::from_cstr`, extraction to `String::View` and `c8*`, sliced views,
and equality after the round-trip.

# var_string_roundtrip_c

AetherC check of string and `StrView` round-trip through `Var::to_string` and
back with `str::from_cstr`, extraction to `StrView` and `c8*`, sliced views,
and equality after the round-trip.

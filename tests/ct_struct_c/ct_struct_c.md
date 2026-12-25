# ct_struct_c

Struct-typed comptime value: `comptime Point corner(u32)` returns a struct
literal, used in `Point p = corner(5);` (AetherC). Expected: exit code 31.

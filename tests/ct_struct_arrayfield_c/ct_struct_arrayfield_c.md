# ct_struct_arrayfield_c

Struct comptime value with the Catpp array field form (pointer plus length).
A fixed-size array field is not supported syntax; a null pointer and length 4
round-trip by value. AetherC and interpreter agree. Expected: exit 0.

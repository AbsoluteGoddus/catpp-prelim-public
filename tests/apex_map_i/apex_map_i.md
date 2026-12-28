# apex_map_i

APEX result map in the interpreter: reads string, integer, float and bool
values by name from the returned `Var` table, reads a nested map inside that
table, checks a missing key gives `VarError::Missing`, and checks a wrong-type
read gives `VarError::WrongType`.

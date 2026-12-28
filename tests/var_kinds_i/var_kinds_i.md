# var_kinds_i

Interpreter check of every supported `Var` kind: all integer widths and
signedness, `f32`/`f64`, `bool`, `c8*`, `String::View`, user-defined struct by value,
empty, table and missing. Checks `type_name`, `to_string`, `as<T>()`, failed
extraction, `==`/`!=`, user type round-trip into and out of a `Var`, and the
string view extract path.

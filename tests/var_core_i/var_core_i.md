# var_core_i

Interpreter check of `Var`: empty, one value, table read, hidden key through `[]`,
missing key is `Err` with `Missing`, exact implicit number conversion, explicit
`as<T>()`, move versus `copy`, and `SendableVar` holding a primitive.

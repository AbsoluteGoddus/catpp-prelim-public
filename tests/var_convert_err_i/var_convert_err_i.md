# var_convert_err_i

Interpreter check that failed `Var::as<T>()` conversions return an `Error` result
with the exact `VarError` variant for empty, missing key, lossy fractional
float, text that is not implicitly parsed, and user-type mismatch, while an
exact conversion succeeds.

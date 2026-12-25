# safe_var_implicit_err_c

Interpreter check that implicit `Var` to `u32` conversion inside a `safe` block is
rejected with E4021, names the source type, target type and the `safe` block,
and suggests `value.as<T>()?`.

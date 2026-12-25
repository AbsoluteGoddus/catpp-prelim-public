# var_sendable_err

`SendableVar` rejects a plain `Var` initializer because `Var` is not `Sendable`.
The compiler reports E4023 and exits 1.

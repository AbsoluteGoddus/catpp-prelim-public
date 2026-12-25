# run_globals

Checks that globals with initializers (`base = 40`, `total = base + 2`) are
set before `main`; `main` reads `total` through a `let` and returns 42.

# user operator[] guarded writes

Checks plain, `?`, `!` and proven `?!` writes through a user `operator[]` that returns `Result<T&, E>`; failed plain/`?` writes leave memory unchanged.

# user at index result enforcement

Checks that a user `.at` that does not return `Result<T, E>` is rejected with E4031 with checked indexing.

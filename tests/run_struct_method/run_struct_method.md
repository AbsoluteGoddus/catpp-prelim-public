# run_struct_method

Checks that a struct with fields, a method using `using this;`, and a named
struct initializer generates correct C: `Pair { .a = 20, .b = 22 }.sum()` is
42, so the program exits with code 42.

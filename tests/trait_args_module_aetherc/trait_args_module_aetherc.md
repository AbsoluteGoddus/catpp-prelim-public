# trait_args_module_aetherc

Checks angle-bracket arguments on a module target with the AetherC backend:
`my_trait<"Hello, World!"> module foo { ... };` passes the string to the trait.
The trait reads the string as a named parameter and with `trait_args(0)`, and
chooses the emitted code from its value. Also checks a unified angle list with
a type argument and a value argument, `fill<i32, 77>`.

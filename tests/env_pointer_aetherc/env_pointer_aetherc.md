# env_pointer_aetherc

Host-side AetherC check for sandbox pointer rules with
`libAether::Sandbox::Pointer<T>`.

Checks allowed `&` into `Pointer`, then rejects raw address-of, integer casts,
`null`, `extern("C")` pointer returns, function pointers, closures capturing
`&`, strings, arrays and pointer fields in structs. Each diagnostic names the
source and the allowed `Pointer` rule.

Run from the repository root:

```sh
./build/catpp.exe tests/env_pointer_aetherc/env_pointer_aetherc.xpp -g AetherC --run
```

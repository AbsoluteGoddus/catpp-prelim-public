# itanium_mangle_c

Checks the Itanium-style C names in emitted AetherC output:
- plain function: `_ZN16itanium_mangle_c5plainEi`
- overload by parameter type: `_ZN16itanium_mangle_c4sameEi` and `_ZN16itanium_mangle_c4sameEj`
- struct method: `_ZN16itanium_mangle_c5Point3sumEi`
- generic instantiation: `_ZN16itanium_mangle_c5id_ofIjEEjj`
- lambda anonymous function: `_ZN16itanium_mangle_c9lambda_51Ei`
- `extern("C")` function stays plain: `puts_c`
- `extern("C")` predeclaration stays plain: `plain_extern_decl`

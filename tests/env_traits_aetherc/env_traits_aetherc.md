# env_traits_aetherc

Host-side AetherC check for forced block traits with
`env.add_symbol<Symbol, [traits]>()`.

Checks direct allow/deny, `using` alias denial, wrapper denial and allowed
privileged wrapper, member/free `operator+` and `operator.` denial, method
pattern denial, constructor-call denial, and composition with `safe` and
`lax proof`.

Run from the repository root:

```sh
./build/catpp.exe tests/env_traits_aetherc/env_traits_aetherc.xpp -g AetherC --run
```

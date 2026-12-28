Checks that an `@c_link` linker flag reaches the link step. The program calls
`catpp_link_probe`, which is only defined by the `-Wl,--defsym,...` flag. The
link fails without `@c_link`; with it, the call resolves to C `abs` and the
test exits 0. Math `@c_link: ["m"]` is covered by `tests/c_link_c`.

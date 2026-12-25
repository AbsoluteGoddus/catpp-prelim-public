# run_operator_overload

AetherC end-to-end test for general operator overloading. Member forms on `M`
and free forms on `F` cover `=`, all compound assignments (`+= -= *= /= %=
&= |= ^=`), `|| &&`, `== !=`, `< <= > >=`, `| ^ &`, `+ -`, `* / %`, unary
`! - ~ + & *`, prefix `++ --`, `[]`, `()`, and `=>`. `!=` and the `>`-family
are derived from `==` and `<`. Also covers a generic free operator template,
operators on a generic struct, overload resolution with exact types, fitting
literals and widening conversions, and unchanged primitive operations. The
program exits 0 when every check passes.

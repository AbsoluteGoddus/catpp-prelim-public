# run_operator_suffix

AetherC end-to-end test for literal suffix operators. Builtin type suffixes
for all standard integer and float types pin the type and keep the value;
user template suffixes (`10ms`, `5m`, `12Ms`, `1.5ms`) and a plain suffix
function (`2k`) resolve to their `operator"..."` functions, including on a
float literal; suffix results feed overloaded operators (`10ms + 5ms`);
longest-run matching and case sensitivity pick `m`, `ms` and `Ms`; the
program exits 0 when every check passes.

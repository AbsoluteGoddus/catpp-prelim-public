# string_class_c

AetherC end-to-end test for `libAether::TL::String` and `libAether::TL::String::View`:
construction from literal, C string and view; copy and move; `len`, `data`, `view`,
`push`, `append`, `clear`, `reserve`, `is_empty`; indexing; range views; comparison
through methods and `==`/`!=`; and `operator.` access through wrapper types.
It prints `string class ok` and exits 0.

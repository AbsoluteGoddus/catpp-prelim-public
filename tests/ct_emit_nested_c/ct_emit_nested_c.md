# ct_emit_nested_c

Nested emit: the inner macro emits statements while the outer macro is
evaluated, and the statements are spliced at the outer call site. AetherC and
interpreter agree. Expected: exit 3.

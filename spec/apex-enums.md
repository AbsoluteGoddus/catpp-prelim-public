# APEX enum variant capture

APEX gets all enum variant names from AST data with a list slot:

```xpp
<!names:variant[]>
```

The `[]` suffix marks a list slot. Every match of the slot appends its raw
text to one comma-separated value, in source order. The slot raw text becomes
`Circle,Rect,Point`. A normal typed slot keeps one value, as before.

Pattern for an enum declaration or enum struct:

```xpp
{0 => (<!e:enum_struct> && 'Shape')
      (<!names:variant[]> | <!skip:node>)* <!end:eof>;}
```

Change `enum_struct` to `enum_decl` for a plain enum. The variant alternative
comes first so every `variant` node is captured; `<!skip:node>` passes over
fields and other child nodes; `<!end:eof>` makes the repeat consume the whole
subtree. A one-variant enum gives that single name (`Only`), not an empty
slot.

The list slot only appends values that the matcher already gets from `Unit`
data. AST units come from `ast::NodeKind::Variant` nodes in preorder, so the
names do not depend on char matching or on re-lexing source text.

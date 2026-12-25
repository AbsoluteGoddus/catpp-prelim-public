# run_enum_struct

Checks `enum struct` with an empty variant and a payload variant: construct
both, `switch` on the tag with `Type::Variant:` cases and `default:`; the
rectangle area 2*5 plus the empty area 0 gives exit code 10.

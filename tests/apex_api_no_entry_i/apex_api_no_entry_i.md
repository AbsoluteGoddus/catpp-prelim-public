# apex_api_no_entry_i

APEX entry errors in the interpreter: a source with no entries returns
`NoEntry` from `match`, `substitute` and `format`; requesting an absent named or
unnamed entry returns `NoEntry`; mixing a bare statement with named entries and
entries that refer to each other are compile errors with the `Mixed` and
`Unresolved` codes.

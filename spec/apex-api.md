# APEX API

Final, 2026-12-24. Implementation notes, 2026-12-25. Not a description of what Cat++ implements. Supersedes the API parts of the older APEX notes and of `drafts/v0/13-apex-plan.md`; the pattern language itself is described in `apex-spec.md`.

**Rule for implementers:** build only what is written here. The open list is closed.

## Calls

```
apex::Conf<typeof(data)> conf = { .source = "...", .axioms = my_axioms };

Result<apex::Match, apex::Error> r = libAether::APEX::match<typeof(data)>("enum", &conf, data);
Result<apex::Match, apex::Error> u = libAether::APEX::match<typeof(data)>("", &conf, data, true);
data = libAether::APEX::substitute<typeof(data)>(&conf, res)?;
c8* out = libAether::APEX::format<c8*>(&conf, values)?;
```

- `conf` holds the APEX source and the matching axioms.
- APEX matches any data: text, tokens, AST nodes, arrays of values and so on. A type becomes matchable through an extension, `apex::Axiom`, which covers reading and writing.
- The name `SAST` is replaced by `Pattern`.
- `match` selects a named entry by default. The optional last `bool unnamed` parameter selects the bare unnamed entry when it is `true`; callers that do not pass it keep named-entry selection.

## Results

- `apex::Error` is an `enum struct` for fatal errors. Variants and payload fields are listed below.
- A failed or partial match is not an error. `apex::Match` holds `finished`, `end` (position in the input's own units, also set for partial matches) and, when finished, the slots as a `Var` in `vars`.
- Slot names are reachable through `operator.` for both runtime and comptime patterns (`res.vars.names`). For comptime patterns a misspelled slot is a compile error.
- A slot value is a `Var` of any supported kind, including a user type copied by value with its type identity; extract it with `as<T>()` (or exact implicit conversion outside `safe`), and ask for its type with `type_name()` / `to_string()` for diagnostics.
- A list slot (`<!names:variant[]>`) yields an array, not a comma-separated string.

### `apex::Error`

| Variant | Payload | Returned when |
| --- | --- | --- |
| `InvalidArgument` | `c8* detail` | A required argument is null or invalid, memory is unavailable, or an axiom write returns failure. |
| `CompileError` | `u32 code; c8* message` | The APEX source does not compile. |
| `NoEntry` | `c8* entry` | The requested named entry is absent, the unnamed entry is requested when absent, or the source has no entries. |
| `Unfinished` | — | `substitute` gets a match whose `finished` is false. |
| `MissingSlot` | `c8* missing` | `format` needs a slot that is absent from the caller's `values` table. |
| `SlotTypo` | `c8* typo` | `substitute` finds a matched slot name that is absent from the match `vars` table. |
| `NoChoice` | — | No branch of a multi-branch `format` choice has all of its values, or the node cannot be formatted. |

## Writing back

- `substitute` changes captured slots, keeps everything else from the original and returns a new value. It fails on an unfinished match. A slot owned by a user axiom is written back through `axiom_write`.
- `format<T>(&conf, values)` builds output from nothing. It takes the first branch of a multi-branch choice whose slots all exist in `values`, like `substitute` branch selection. A branch with no slots (a literal-only branch) always succeeds. If no branch succeeds, it returns `NoChoice`. A slot owned by a user axiom is formatted through `axiom_write`.

## Entries (formerly match paths)

```
<$digits>: <$u32>;
<@number>: <$digits>;
<@pair>:   <$digits> ',' <$digits>;
```

- Entries are named; there are no numeric IDs.
- Entries cannot refer to each other. Shared parts go in `<$type>` definitions.
- A single bare statement is allowed as an unnamed entry. Mixing it with named entries is an error.
- `match(..., true)` selects the bare unnamed entry. The default `match(...)` selects a named entry.

## `apex::Axiom`

A user type becomes an APEX type through the `apex::Axiom` extension. The user defines the type and its methods in their own module and adds:

```
extend MyModule::MyType by apex::Axiom;
```

No compiler edit is needed. Axiom types work in the C backend, in the interpreter and in comptime. A pattern can name the type by its short name or its qualified name.

### Required methods

```
apex::AxiomMatch axiom_read(libAether::v0::str::StrView input, usize pos);
libAether::v0::str::StrView axiom_write(libAether::TL::Var slots);
```

`apex::AxiomMatch` is:

```
pub struct AxiomMatch {
    public:
    bool finished;
    usize end;
    libAether::TL::Var slots;
};
```

Read side (`axiom_read`):

- Parse one value from `input` starting at byte offset `pos`.
- Return `finished = true`, the exclusive end offset `end`, and the matched members in `slots`.
- Return `finished = false` when the input at `pos` is not this type.
- `slots` is a named `Var` table (`Var::table()`), not a fixed struct. Each member is a named key such as `slots.x`. Future member kinds (data, hooks) can be added as more named keys without changing the extension shape.

Write side (`axiom_write`):

- Accept a `Var` table of the same named members and return a `StrView` holding the formatted text.
- Return an empty `StrView` with null `data` on failure.
- The write side is used by `substitute` and `format` when a slot has this axiom type.

### Optional text helpers

User read/write methods can use these public helpers in `libAether::APEX`:

```
c8* text_copy(libAether::v0::str::StrView s);
c8* text_number(i64 x);
c8* text_join(c8* a, c8* b);
```

They allocate the result and work in both the C backend and the interpreter.

## Choices made during implementation

- A user axiom type can be named in a pattern by its short name (`Point`) or by
  its source-qualified name (`UserTypes::Point`). Both backends register both
  names for each `extend T by apex::Axiom` target; the compiler-internal
  unit-prefixed name is not part of the pattern language.
- A source with no entries is reported as `NoEntry` by `match`, `substitute`
  and `format`. The parser still reports its own `NoPath` code; the public API
  maps that condition to `NoEntry` with the requested entry name (empty for the
  unnamed entry).
- Mixing a bare statement with named entries is a `CompileError` with code
  `Mixed` (4005). An entry referring to another entry through `<$name>` is a
  `CompileError` with code `Unresolved` (4003); only `<$type>` definitions can
  be shared.
- `Conf.axioms` is reserved and unused. Keep the field in the struct; user
  axioms are discovered from `extend T by apex::Axiom`. Tests pass `.axioms = 0`.
- Tests: `apex_api_c`/`_i` (named and unnamed entries, list slot array, all
  `apex::Error` variants, substitute, format, user axiom, comptime),
  `apex_api_no_entry_c`/`_i` (empty source, absent entries, entry mixing and
  entry references), `apex_api_qualified_c`/`_i` (short and source-qualified
  axiom names, text helpers), and `apex_trait_apex_aetherc`/`_i` (APEX match
  from a block trait body). `apex_api_typo_c`/`_i` covers a misspelled slot in
  a comptime pattern.

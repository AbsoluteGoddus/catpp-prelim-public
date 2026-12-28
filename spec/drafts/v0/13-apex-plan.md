# 13 — APEX design and plan

Status: `[done]`. APEX A1-A13 live in `include/libAether/apex/`
(`pub module libAether::v0::apex`); the files are included by
`include/libAether.xpp`. The old `include/libAether/apex.xpp` wrapper was
removed in refactor step 7.
Source spec: `C:\Claude-Memory\projects\apex-spec.md` (revision 2).
APEX = Aether Parsing Expression. It will live in `libAether`.

## Why now

The scoped `emit { ... };` macro syntax is in (commit e21495a). The next macro
syntax needs APEX for pattern matching over tokens and AST nodes, so APEX is
the next feature to build before that macro work starts.

## Scope for v0

- Module: `libAether::v0::apex` (single module first; split later if needed).
- Input: APEX source text as `c8*` / `String::View`, plus a context.
- Output: a compiled APEX program, reused across matches.
- Match: `match(program, path_id, input, &finished)` returns a result with the
  matched span and the named-slot values.
- Everything allocates from `Arena&` (no hidden globals) and returns a result
  type on failure.

## Data model

- `ApexValue`: tagged value for slots: int (`i64`), float (`f64`), string
  (`String::View` slice of the input), char, bool, plus a source span.
  Typed matching uses the axiom types (`char`, `bool`, `u8..u64`, `i8..i64`,
  `float`, `string`); `int` maps to `umax`/`imax` by sign.
- `ApexNode`: kind + children + optional saved-slot name/type + span in the
  APEX source. Kinds: literal, sequence, alternation, optional, repetition
  (lazy `*`/`+`), bounded repetition (`#a..b`), negation, until (`...`),
  conjunction (`&&`), named slot, type reference, predicate call, forward
  reference, raw block.
- Forward references are unresolved links during construction and become
  direct pointers to already-built nodes at finalization. This keeps
  recursive patterns finite (the graph may have cycles). No node is copied
  during resolution.
- `ApexContext`: axioms (built in, not overwritable), context header
  definitions (prepended before user source), and a table of predicate
  bindings: name -> host function pointer with the signature
  `bool fn(Arena&, String::View value, Span sp)`. No closures; a bound function
  pointer plus an opaque `void*` user data pointer covers context.

## Compile pipeline

1. **Lex/parse APEX source**: definitions `<$name>: expr;`, match-paths
   `{id => expr;}`, legacy single bare statement = path 0. Any mix of a bare
   statement and explicit paths is an error. Duplicate path ids are an error.
2. **Build program**: precedence from the spec: `|`, `&&`, juxtaposition, `~`,
   `...`, `*`/`+`, `#a..b` (tightest). Raw blocks `{...}` invert quoting;
   `<<...>>`, `((...))`, `[[...]]` escape literals inside them.
3. **Finalize**: resolve every `<?name>` forward reference to its definition;
   an unresolved name is a compile error (reported with the APEX span).
4. **Match**: recursive matcher over `(node, input, pos, slots)`. Lazy
   repetition and `...` stop at the first position where the rest of the
   pattern can match (backtracking). `&&` matches both operands against the
   same input; their consumed spans must agree. `~expr` keeps the operand's
   span rule; negation only changes acceptance. `finished` is true only when
   the whole requested path matched.

## Error reporting

- APEX compile errors (bad syntax, duplicate path id, unknown forward
  reference, redefining an axiom) use E4xxx codes and carry the APEX source
  span. When an APEX pattern comes from a macro's emitted text, the macro
  origin chain (macro definition, emit scope, call site) must be attached
  the same way scoped `emit` errors attach it today.
- Match failures are normal results (`finished = false`), not diagnostics.
  Predicate failures return false to the matcher.

## Host interface for macros (A6)

- Interpreter builtins for comptime macros:
  `match_tokens(pattern, [path,] input)` and
  `match_ast(pattern, [path,] input)`. `pattern` is APEX source text (compiled
  per call for now); `path` is an integer path id (default 0). `input` is a
  `TokenList` from `host_lex`, an AST node handle from `host_parse`, or source
  text (lexed or parsed by the builtin).
- Results are builtin structs: `ApexMatch { found, finished, code, path,
  start, end, slots, message, text, line, col }` and
  `ApexSlot { present, value, tag, boolean, raw, start, end, unit_start,
  unit_end, node }`, read with `apex_slot(match, name)`.
- Unit domain: `host_lex` tokens become `apex::Unit` values (Bof/Eof skipped,
  and the `i32 __exec_snippet() { ... };` wrapper is stripped); `host_parse`
  nodes become a preorder `Unit` stream after unwrapping a snippet Block and
  Return wrapper. Positions in unit mode are unit indices.
- Token primitives: `token`, `ident`, `number`, `literal`, `keyword`, `punct`,
  `error`, `eof`, `bof` plus token kind words (`int`, `float`, `string`,
  `char`); AST primitives: `node`, `binary`, `ident`, `int_lit`, and all
  `node_kind_name` values. Literals compare `Unit.text` or `Unit.alt`;
  axioms map token/AST literal units to typed values (u32, bool, string, ...).
- APEX compile errors record the APEX code/message/line/col and attach the
  macro origin chain (macro definition, APEX call span inside the macro, macro
  call site, parent frames) with `Program::gen_diag_synth`, so both human and
  agent views show the full chain. Nested generated calls inherit the parent
  chain.
- The interpreter does not execute raw libAether arena code: the host
  `apex_host` module runs APEX natively inside `catpp.exe`, and macros see only
  the `ApexMatch`/`ApexSlot` builtin values. Raw `catpp_alloc_zero`-style host
  calls remain unavailable to comptime macros.

## Pattern reuse, expansion depth and caching (A7)

- `apex_pattern(name, source)` registers a named pattern fragment for the
  current compilation and returns the builtin struct `Pattern { ok, code,
  defs, name, message, line, col }`. A pattern fragment contains only
  definitions (`<$name>: ...;` and `<!name>: ...;`); match paths and bare
  statements are rejected with E4011.
- Registered patterns share one definition namespace: pattern sources are
  joined into one shared header that is prepended to every pattern at compile
  time. A pattern or a pattern definition refers to any shared definition with
  `<?name>` (or `<$name>`), so a pattern in one macro can build on definitions
  registered by another macro. Registering the same name and source again is
  idempotent. A different source for a used name, or a definition that already
  exists in another pattern, fails with E4010.
- Pattern-source errors report E4xxx with line/col inside the pattern source and
  include the pattern name. Errors found later while finalizing a shared
  pattern during a match report the pattern name and line/col there; the macro
  origin chain still points at the real user source call.
- Macro expansion depth is limited to 8 nested expanding macro calls. Depth 1
  is a macro called from user code; every generated call adds one level. A call
  past the limit reports E4012 with the full origin chain in both the human and
  agent views. Direct self-recursion keeps its explicit E4004 error.
- Program cache: one `ApexState` per interpreter (one compilation pass) holds the
  pattern registry, the joined pattern header, a pattern version and a cache of
  compiled pattern entries. The cache key is (macro definition span/name,
  pattern version, pattern text); each entry holds the compiled program and its
  host `ApexContext`. Repeat matches in the same macro reuse the entry; a new
  pattern registration bumps the version and empties the cache. Cache entries
  are per macro, not shared between macros; only the pattern registry and the
  joined pattern text are shared.
- Measured cache benefit: one macro loop with 30,000 repeated `match_tokens`
  calls on the same 3-definition pattern and one pre-lexed token list took a
  median 1040 ms on the A6 baseline binary and 547 ms with the A7 cache (3
  alternating runs each), so the cache is kept.
- Refactor steps 30-35 reuse the same cached pattern machinery outside user
  macros: `code/v0/shared/typetext.xpp` keeps one type-text pattern per
  `Program` (`typetext::Pattern`, hash-indexed by input text), and
  `code/v0/shared/parser.xpp` keeps one token-unit recognizer pattern per
  parse unit (`PatCache`). Both use the library APEX parser/matcher and keep
  diagnostics and generated C byte-identical.

## Declarations, generated members and result structs (A8)

- `host_parse` accepts declaration source before falling back to the snippet
  wrapper. It parses the text with the normal top-level parser: one item
  returns that declaration node (struct, class, enum struct, function, module
  or other item); several items return the file module root (node 1).
- Declaration parts are matchable: `Unit.detail` carries `AstNode.text2`
  (field type, parameter type, function return type). Literals compare
  `text`, `alt` and `detail`, the primitive `<detail>` matches any node with
  a type detail, and `&&` combines kind, name and type on one node, for
  example `<!f:field> && 'u32' && 'x'`. Field and parameter slots expose raw
  text `"Type name"` (`"u32 x"`, `"u32 a"`), so matched parts can be reused
  to build new declarations. Function signatures are matched on a Function
  declaration node (return type and Param children, body consumed by `...`).
  `class` is the same `Struct` node kind as `struct` in v0.
- Bare comptime macro calls are accepted as module items and struct members
  (`grow();`, `add_field();`). Scoped `emit { ... };` expands in the context
  of the call parent: a Block is parsed as statements, a Module/Namespace as
  declarations, a Struct as members and an EnumStruct as variant members. In
  expression position it is parsed as an expression and replaces the call.
  Generated nodes keep the same origin chain fields as statement emits. After declarations/members are emitted the
  comptime pass re-runs `process::analyze` over the updated units and keeps
  the new symbol table and extension bindings in the shared `Program`, while
  preserving the origin frame table and pass flags. Stale pre-comptime
  processing diagnostics (unknown names and types, extension checks) are
  replaced by the fresh pass, so code that names a generated declaration
  resolves; new diagnostics on generated nodes get the full origin chain.
- Result structs: `apex_result(match)` returns a dynamic `ApexResult` value
  with one field per named slot of the match and the slot value as the field
  value. Field types follow the slot value tag: int -> `i64`, float -> `f64`,
  bool -> `bool`, string/char -> `c8*`. A macro reads slots by field name
  (`r.name`, `r.f1`) instead of calling `apex_slot` for each slot. This is
  the v0 `std::meta` integration: the `ApexResult` marker type is built in
  and the struct layout is generated by the host/interpreter, with no
  separate `std::meta` module. The interpreter also supports `+` on string
  values so macros can build declaration text from slot raw fields.

## Source files and per-function cache (A9)

- APEX source for macros has three supported homes: an inline string
  literal, a comptime string constant (module/global or local), and a file
  loaded at compile time with `apex_file(path)`. `apex_file` resolves a
  relative path against the directory of the source file that contains the
  call; absolute paths are used as given. The file text is cached per
  compilation in `ApexState`, so repeated calls in one compilation do not read
  the file again. A missing or unreadable file reports E4013 with the macro
  origin chain. File patterns and patterns compose directly:
  `apex_pattern("g", apex_file("pattern.apex"))` and
  `match_ast(apex_file("pattern.apex"), input)`.
- The compiled program cache is explicitly per comptime function: the key is
  (comptime function definition span and name, pattern version, pattern
  text). Every call inside one comptime function shares one entry, including
  calls in loops and nested generated calls; two different comptime functions
  with the same pattern keep separate entries. A new pattern registration
  bumps the pattern version and clears the cache. The key already used the
  macro definition span/name in A7; A9 formalizes this rule and makes it
  observable with `apex_cache_stats()`.
- `apex_cache_stats()` returns the builtin struct `ApexCacheStats { u32 hits;
  u32 misses; u32 compiles; u32 entries; u32 pattern_version; }`. Hits and
  misses count cache lookups, compiles counts new entries compiled, entries is
  the current cache size and pattern_version is the current pattern version.
  The builtin marker type is known to `process::is_builtin_type`.

## Packrat memoization (A10)

- Named definitions (`<$type>`, `<?forward>` and typed slot definitions) are
  memoized per match in `MatchCtx`. The cache key is the definition node, the
  input position (byte offset in text mode, unit index in unit mode), and the
  current slot environment pointer. Bindings are immutable arena nodes, so an
  environment pointer identifies one stable slot state and keeps back-references
  and typed slots correct.
- On a miss, the matcher collects all outcomes of the definition at that state
  by running the existing continuation matcher with an internal `Collect`
  continuation. The cached outcomes keep the normal alternative/lazy order and
  each stores the end position and resulting environment. The caller's
  continuation then tries the outcomes in order until one succeeds; failed
  outcomes and empty outcome lists are cached too. A recursive lookup of an
  active entry replays its current seed outcomes (see A11).
- The cache lives only for one top-level match. Text and unit-domain matching
  share the same mechanism. `MatchResult` and `CoreMatch` report `memo_hits`,
  `memo_misses` and `memo_entries` so tests can observe cache use. Predicates
  and primitive bindings are assumed stable within one match.

## Left recursion (A11)

- A memo entry is marked active while its body is collected. A recursive
  lookup that reaches an active entry replays the current seed outcomes and
  increments the match cycle counter. After the first collection, if a cycle
  was seen, seed growing reruns the definition body with the current outcomes
  as the seed and merges new outcomes until no new outcome appears.
- Outcomes are compared by end position and slot environment contents (tag,
  value, raw slice and unit span), not by binding pointer, so repeated seed
  rounds do not loop on fresh arena bindings. Done entries at the same
  position and environment are invalidated before each growth round so mutual
  left recursion recomputes its partners with the new seed. Growth stops at a
  fixed point, 100000 rounds or the match step limit.
- The spec expression pattern (`1+2+3;`, parenthesized terms) and mutual left
  recursion (`A -> B -> A`) work in text and unit modes. This replaces the A10
  in-progress-entry failure.

## Host predicates (A12)

- `host_ctx` registers six standard predicate bindings for compiler macros:
  `is_alpha` (non-empty ASCII letters), `is_alnum` (ASCII letters and
  digits), `is_digit` (ASCII digits), `is_space` (ASCII whitespace),
  `is_identifier` (first ASCII letter or `_`, then letters, digits or `_`),
  and `not_empty`.
- Predicates work as wildcards `<&name()>` in token and AST unit mode (the
  value is the unit raw text), in `where` clauses `<&name(x)>` over the
  matched span text (units joined by single spaces), and in AST matching.
  They use the same `PredBinding` table as the library API; library callers
  can still register custom predicates with `ctx_add_pred`.

## Program dump (A13)

- Library: `program_dump_human(Arena&, ApexProgram&)`, `program_dump_agent(Arena&,
  ApexProgram&)` and `program_dump(Arena&, ApexProgram&, bool agent)` return `String::View`.
  The human view is a readable indented tree with node ids, spans, slot and
  predicate text, repetition bounds, axiom/primitive/back-reference flags and
  resolved target node ids. The agent view is JSON Lines with one binding
  record per definition, slot definition and match path, then one node
  record per tree node (id, parent, depth, kind, span, text, text2, bounds,
  flags and target). Node ids are assigned in binding order before output and
  target links print ids instead of expanding targets, so recursive patterns
  and cyclic target links are safe.
- CLI: `catpp --apex-dump <file>` reads `<file>` as APEX source, compiles it
  with the standard host context (standard host predicates and token/AST
  primitives) and writes the dump to `-o` or `<stem>.apex.txt`. Human text is
  the default; `--dFormat=agent` selects JSON Lines. Compile errors use the
  `error_human`/`error_agent` views on stderr and exit 1. The flag is separate
  from `--dAST`/`--dToken`, `-g`, `--interp` and `--run` (usage error with
  them). DOT output is skipped for now.

## Milestones

- A1: `ApexValue`, `ApexNode`, arena storage, result type.
- A2: parser for definitions, match-paths, raw blocks, all operators; unit
  tests for precedence and errors.
- A3: program build + forward-reference finalization (recursive pattern test).
- A4: matcher core for axioms, literals, groups, alternation, lazy `*`/`+`,
  `...`, `#a..b`, `~`, `&&`, named slots and back-references, predicates.
- A5: match-path selection, `finished`, slot results with spans.
- A6: macro integration (token/AST matching, origin chain on APEX errors).
- A7: shared named patterns, expansion depth limit E4012, multi-level error
  location tests, measured program cache per macro/pattern/pattern.
- A8: declaration matchers (`host_parse` declarations, `detail` type text,
  field/param raw text), generated types/members in module/struct/enum struct
  context with program refresh and origin chains, typed result structs from
  named slots (`apex_result`), AetherC and interpreter tests, wrong generated
  member error tests in both views.
- A9: APEX source in inline strings, comptime string constants and
  `apex_file`; compile-time file cache; explicit per-comptime-function program
  cache rule and `apex_cache_stats()` with `ApexCacheStats`; tests in AetherC
  and interpreter plus missing-file error test.
- A10: packrat memoization of named definitions with environment-aware cache
  keys, outcome replay in continuation order, text and unit-domain matching,
  and `memo_hits`/`memo_misses`/`memo_entries` on `MatchResult` and
  `CoreMatch`.
- A11: left recursion by seed growing over cached outcomes, including direct
  and mutual left recursion, environment-aware outcome comparison and typed
  slot values through recursive matches.
- A12: standard host predicate bindings for compiler macros (`is_alpha`,
  `is_alnum`, `is_digit`, `is_space`, `is_identifier`, `not_empty`) in token
  and AST matching and `where` clauses.
- A13: program dump in human text and JSON Lines from the library
  (`program_dump_human`, `program_dump_agent`, `program_dump`) and the compiler CLI
  (`--apex-dump` with `--dFormat`), with tests for both views and errors.
- Choices made in A6: APEX moved into `include/libAether.xpp` (rXPP cannot
  reopen a module from a second file); callback ABI uses `Arena*` (rXPP rejects
  reference-containing function pointer fields); unit-domain matcher reuses the
  text matcher; AST root unwraps a one-child Block/Return; wrapper tokens from
  `host_lex` are stripped; patterns compile on each `match_tokens`/`match_ast`
  call (no program cache yet).
- Choices made in A7: a pattern is a definitions-only fragment (no paths);
  patterns are flattened into one shared definition namespace; pattern
  re-registration is idempotent by name+source; expansion depth limit is 8
  nested expanding macro calls (depth 1 = call from user code); the program cache
  key includes the macro definition span/name, pattern version and pattern
  text; failed pattern compiles are cached too; cache invalidates on any new
  pattern registration.
- Choices made in A8: `host_parse` tries a declaration parse first and keeps
  the snippet fallback; a single top-level item returns that node, several
  items return the implicit file module root; `class` maps to `Struct` with no
  separate class node; function signatures are matched on a Function
  declaration node (the body is ignored with `...`); `detail` is compared by
  literals as well as the `<detail>` primitive; `apex_result` fields are the
  named slots present in the match result, in matcher slot order, typed from
  the APEX value tag (not the original declared type); `ApexResult` is a
  builtin marker type and has no fixed field layout; generated declarations
  trigger a second `process::analyze` pass over the file units while keeping
  the existing origin frame table.
- Choices made in A9: APEX source can be an inline literal, a comptime string
  constant, or `apex_file(path)` relative to the source file containing the
  call; `apex_file` returns a temporary string value and errors with E4013
  when the file cannot be read; program entries are per comptime function
  definition (not per call site, not shared between functions); cache
  invalidation stays a full clear on a new pattern version; file texts have
  their own per-compilation cache and are not cleared by pattern changes;
  `apex_cache_stats()` is a macro-visible builtin struct.
- Choices made in A10: memoization covers named definitions only (type refs,
  forward refs and typed slot definitions), not arbitrary expression nodes;
  one entry is kept per definition/position/environment state within a single
  match; outcomes are collected in the existing CPS search order rather than
  building a second parser; environment pointers are part of the key and
  immutability makes them safe; A10 first returned false for an in-progress
  entry, and A11 replaced that guard with seed growing; the cache is per match
  and never shared with the A9 program cache or between macro calls; memo counters
  are exposed on match results but not added to host `ApexMatch`.
- Choices made in A11: left recursion uses seed growing inside the A10 memo
  entry rather than a separate parser; active entries replay current outcomes;
  outcomes are deduplicated by end position and binding contents; done peers
  at the same position/environment are invalidated per growth round for mutual
  recursion; growth has a 100000-round cap and the existing 2,000,000-step
  limit.
- Choices made in A12: the host registers a fixed six-predicate standard set
  (ASCII character classes plus `not_empty`) instead of exposing predicate
  registration to comptime macros; predicates test the whole value slice
  (so a multi-character ident token must be all letters for `is_alpha`);
  custom predicates remain a library-level `ctx_add_pred` feature.
- Choices made in A13: both the library dump and the CLI flag are implemented;
  human text is the default and `--dFormat=agent` selects JSON Lines; node ids
  are stable within one dump and target links print ids instead of expanding;
  `--apex-dump` treats the input file as APEX source with the standard host
  context and writes `<stem>.apex.txt` unless `-o` is given; DOT is not included.

## Open questions

- APEX source location for macros: resolved in A9 as inline string literal,
  comptime string constant (module/global or local), or `apex_file(path)`
  loaded at compile time relative to the source file.
- Program cache scope: resolved in A9 as per comptime function definition (all
  calls in one function share one compiled program; different functions get
  separate entries), invalidated when a pattern version changes.
- Packrat memoization: resolved in A10 as a per-match cache of named
  definition outcomes keyed by definition node, input position and slot
  environment; see the A10 section.
- Left recursion: resolved in A11 by seed growing the cached outcomes of
  active entries; see the A11 section.
- Host predicate bindings: resolved in A12 with six standard predicates
  registered in `host_ctx` for compiler macros; see the A12 section.
- Program visualization/debug tooling: resolved in A13 as both a library
  dump function and the compiler CLI flag `--apex-dump`, with human text by
  default and JSON Lines for `--dFormat=agent`; DOT is skipped for now.
- Result struct shape for slot values: resolved in A8 as a per-match dynamic
  `ApexResult` struct from `apex_result(match)` (the v0 `std::meta`
  integration); a fixed slot table (`ApexSlot`) remains available with
  `apex_slot`.

## Progress

- A1 (done): `include/libAether/apex/core.xpp` and `program.xpp` start module
  `libAether::v0::apex` with `Span`, `ApexValue` tags/getters, `ApexNode` kinds and arena child
  arrays, `ApexDef`/`ApexPath`/`ApexProgram`, `ApexContext` with predicate and
  primitive binding tables plus header text, `ApexError`, and `error_human` /
  `error_agent` views. Test: `tests/apex_a1_c`.

- A2 (done): parser in `include/libAether/apex/parser.xpp`: definitions (`<!slot>:`, `<$type>:` with
  `where`), explicit match paths (`{n => expr;}`), legacy single bare
  statement as path 0, raw blocks with `<<>>`, `(())`, `[[]]` literals, all
  operators in precedence order, bounds `#a..b`/`#a..*`, spans, and parse
  errors E4001-E4009 with human and agent views. Test: `tests/apex_a2_c`.

- A3 (done): `finalize_source` and `compile_source` resolve forward
  references, type references and typed slots to their definition nodes
  (cyclic program), set axiom ids (including `int`), and check predicate
  bindings; errors E4003 and E4006 carry spans and both views. Test:
  `tests/apex_a3_c`.

- A4 (done): continuation matcher in `include/libAether/apex/matcher.xpp`: literals, raw blocks,
  sequences, alternation, optional, lazy `*`/`+` and `#a..b`, `...`, `~`,
  `&&` with span agreement, typed and slot-definition slots, back-references,
  predicate wildcards, `where` conditions, recursive targets, text axiom
  matchers (with primitive override), and `match_root`. Test:
  `tests/apex_a4_c`.

- A5 (done): match API in `include/libAether/apex/match_api.xpp`: `match_path`, `match_path_at` and
  `match_default` (path 0), `MatchResult` with `found_path`, `finished`,
  matched span/text, and `SlotValue` results (name, typed value with span,
  raw slice). Partial matches report the furthest matched position and its
  slots. Test: `tests/apex_a5_c`.

- A5 fixes: empty slot type after `:` is a syntax error; identifiers accept
  `;` as in `<!;abc>`; a trailing `...` before `where` is a terminator.
  Tests extended in `tests/apex_a2_c` and `tests/apex_a4_c`.

- A6 (done): unit-domain matcher (`apex::Unit`, `match_units_path`,
  `match_units_path_at`, `match_units_default`), host bridge
  (`code/v0/shared/apex_host.xpp`) building token units from `host_lex` and
  preorder AST units from `host_parse`, token/AST primitive names, interpreter
  builtins `match_tokens`, `match_ast`, `apex_slot`, and APEX error origin
  chains in both human and agent views. Tests: `tests/apex_a6_c`,
  `tests/apex_a6_tokens_c`, `tests/apex_a6_ast_c`, `tests/apex_a6_macro_c`,
  `tests/apex_a6_macro_i`, `tests/apex_a6_error_human`,
  `tests/apex_a6_error_agent`, `tests/apex_a6_nested_human`,
  `tests/apex_a6_nested_agent`.

- A7 (done): shared patterns (`parse_pattern_source`, `apex_pattern`,
  `Pattern`), per-compilation pattern registry and program cache in
  `apex_host`, expansion depth limit E4012 with origin chain, and two/three
  level generated-code APEX error location tests. Tests:
  `tests/apex_a7_pattern_c`, `tests/apex_a7_depth_limit`,
  `tests/apex_a7_depth_over_human`, `tests/apex_a7_depth_over_agent`,
  `tests/apex_a7_loc2_human`, `tests/apex_a7_loc2_agent`,
  `tests/apex_a7_loc3_human`, `tests/apex_a7_loc3_agent`.

- A8 (done): declaration matching and generation. `host_parse` parses
  declarations first, `Unit.detail` exposes field/param/return type text,
  field and param slots expose `"Type name"` raw text, bare macro calls are
  accepted at module and struct member positions, and emit expands in module,
  namespace, struct and enum struct context. Generated declarations trigger a
  fresh processing pass whose symbols replace the shared `Program` table and
  whose stale diagnostics are refreshed; generated nodes keep the origin frame
  chain. `apex_result(match)` builds a typed result struct from named slots
  (v0 `std::meta` integration) and comptime string `+` concatenates text.
  Tests: `tests/apex_a8_decl_match_c`, `tests/apex_a8_decl_match_i`,
  `tests/apex_a8_gen_c`, `tests/apex_a8_gen_i`, `tests/apex_a8_result_c`,
  `tests/apex_a8_result_i`, `tests/apex_a8_bad_member_human`,
  `tests/apex_a8_bad_member_agent`.

- A9 (done): APEX source locations and per-function program cache.
  `apex_file(path)` loads APEX text at compile time relative to the source
  file and caches each file per compilation; unreadable files report E4013.
  Inline literals and comptime string constants are supported and tested.
  `apex_cache_stats()` returns `ApexCacheStats`; the cache key is the
  comptime function definition span/name, pattern version and pattern text.
  Tests: `tests/apex_a9_source_c`, `tests/apex_a9_source_i`,
  `tests/apex_a9_cache_c`, `tests/apex_a9_cache_i`,
  `tests/apex_a9_bad_file_human`.

- A10 (done): packrat memoization of named definitions in
  `include/libAether.xpp`. The cache key includes definition node, input
  position and slot environment; outcomes are collected once with an internal
  continuation and replayed through the caller's continuation in priority
  order. Works for text and token/AST unit matching; `MatchResult` and
  `CoreMatch` expose `memo_hits`, `memo_misses` and `memo_entries`.
  Tests: `tests/apex_a10_memo_c`, `tests/apex_a10_units_c`,
  `tests/apex_a10_units_i`.

- A11 (done): left recursion in named definitions by seed growing inside the
  A10 memo entry. Active entries replay seed outcomes; cycle detection starts
  growth rounds with environment-aware outcome deduplication and peer
  invalidation for mutual recursion. The spec expression pattern, typed slots
  and mutual left recursion work in text and unit modes. Tests:
  `tests/apex_a11_leftrec_c`, `tests/apex_a11_units_c`,
  `tests/apex_a11_units_i`.

- A12 (done): standard host predicate bindings in `code/v0/shared/apex_host.xpp`.
  `host_ctx` registers `is_alpha`, `is_alnum`, `is_digit`, `is_space`,
  `is_identifier` and `not_empty`; token/AST wildcards, `where` clauses and
  AST matching use them. Tests: `tests/apex_a12_predicates_c`,
  `tests/apex_a12_predicates_i`.

- A13 (done): program dump in `include/libAether.xpp` and `code/v0/cli.xpp`.
  Library functions `program_dump_human`, `program_dump_agent` and `program_dump`
  render bindings, slot definitions, paths and node trees; CLI flag
  `--apex-dump` reads an APEX source file, uses the host context, writes
  `<stem>.apex.txt` (or `-o`) and reports compile errors in human or agent
  view. Tests: `tests/apex_a13_dump_c`, `tests/apex_a13_dump_human`,
  `tests/apex_a13_dump_agent`, `tests/apex_a13_error_agent`; `tests/cli_help`
  covers the new option.

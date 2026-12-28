# X++ environment and sandboxing

Design notes, 2026-12-23. This is language and API design, not a description of what Cat++ implements.

**Rule for implementers:** build only what is under "Agreed". Ask about anything under "Open" before you build it. The design can change later; do not treat it as fixed forever.

## Background

The current API (`code/v0/api/api.xpp`) sandboxes with flags in `catpp::Options` (`Sandbox { read_files, write_files, host, stdio, exec, root }` and `Limits`), presets `options_safe()` and `options_full()`, and a root path check. Only reads are really enforced (the API's `read_text`/`load`, and `apex_file` in the interpreter); `sb_write`, `sb_host`, `sb_stdio` and `sb_exec` are stored but never read.

AbsoluteGoddus wants that replaced by a capability model, closer to how WASI, Joe-E and Jo do it:

- Lua / LuaJIT: no built-in sandbox. Hosts pass a private `_ENV` table to `load`. `debug` escapes it, binary bytecode is unverified, and the FFI needs its own restrictions (BeamNG bans `ffi.load`, function pointers, `ffi.cast`, pointer arithmetic and pointer writes). No step or memory limits in Lua.
- WASI / Wasmtime: a module starts with no authority and gets only the imports the host links, one per capability. Files arrive as handles, not paths.
- Joe-E / E / Jo: objects start with no capabilities except those passed to them. Exposing an object exposes everything reachable through it.
- Deno: default-deny permission flags. Still ambient authority, and FFI escapes it.
- Python RestrictedPython: guards only; the environment you pass is the boundary.

## Agreed

### Naming

- The class is `Environment`, spelled out. As a rule, no abbreviations in names.
- Old name `Env` is replaced; update the API, the selftests, the CLI and the LSP.

### Default deny, symbols as capabilities

- A fresh environment gives nothing. Code inside it runs with no authority except what is handed to it.
- `environment.make_symbol_available<libAether::Thread>()` makes that symbol, and only that symbol, available to everything the environment executes. It may call other symbols that were not given, but only that symbol can reach them.
- Example pattern to aim for:

```xpp
let env = catpp::Environment();
env.make_symbol_available<libAether::Thread>();
```

- There is only one remaining flag: it allows `extern("C")` and including C headers. Without it neither is allowed, whatever symbols are given.

### Comptime instantiation sandboxing

- Symbol selection works at the comptime instantiation level. Passing `libAether::Thread<void (u32)>` makes only that instantiation available to the child.
- Any comptime argument that does not matter is written `_`:

```xpp
// libAether::Sandbox::AllowDirectory<P: str, UseAsLogger: bool>
env.make_symbol_available<libAether::Sandbox::AllowDirectory<"./safe/", _>>();
```

- A path capability such as `AllowDirectory<"./safe/">` is a comptime symbol. Because only that exact instantiation is allowed, code inside the environment can access files in that directory and cannot escape it.

### Pointers

- Raw pointers are invalid to use inside a sandbox unless explicitly allowed.
- Eventually pointer work goes through a `libAether::Sandbox::Pointer` wrapper.
- The only pointer operation allowed inside the sandbox is `&`, to place an object into `Pointer`.

### Decided (wave 4)

#### Library handle structs

- A library handle struct is an opaque type such as a thread, a file or a socket that holds private fields and gives no raw pointer.
- A library handle struct is a normal value type for the sandbox. It needs no capability of its own.
- The sandbox judges what the code may create: a handle can only come from a function the environment allows with `add_symbol<Sym, [traits]>`, and the type needs no pointer exception.
- A handle may be stored, passed and returned inside the sandboxed call.
- A handle may not be turned into an address, copied byte by byte, or read through a pointer.
- If a handle outlives the sandboxed call, the rule for `&` stays: there is no lifetime analysis yet. Record it as open; do not add a probabilistic check.

#### Path literal arguments

- A path literal is a string value (`str`, i.e. `const c8[]`), not an address.
- Sandboxed code may pass a path literal to a file function the environment allows. The pointer rule must not reject it.

#### String literal construction

- `String("literal")` is allowed in a sandbox. A string literal is not a
  runtime pointer into user memory, so the pointer rule must not deny it. Raw
  `c8* p = "literal"` stays denied: the sandbox denies raw pointers outright,
  so a string literal must not become one. `String("literal")` and path
  literals are the allowed ways to use string text.
- Pointer checks inside library handle methods are narrowed (decided wave 9).
  Only the operations a handle method needs for its own internal work are
  exempt. For `String`, those are its private buffer, `null` checks and the
  `realloc`/`malloc`/`calloc` result used to grow that buffer. A general bypass
  for every library handle is not allowed: another `libAether::` handle method
  gets the same pointer diagnostics as user code.
- Passing a real runtime pointer to the String constructor is still denied with
  `R1024`, like any other pointer source outside `libAether::Sandbox::Pointer`.
- Access to a path is controlled by the `AllowDirectory` hook. A write to a directory the environment did not allow must fail with the existing directory diagnostic.
- `catpp_write_file` inside a sandbox must compile and then fail at the directory check, not fail at compile time on the pointer rule.

#### Handle exemption table (decided wave 10)

This table is the complete list of library handle exemptions. A handle type gets
no exemption without a row here and a passing sandbox test named in that row.
Everything not listed keeps `R1024`. The compiler enforces the table: the gate
script `tests/sandbox_exempt_gate.sh` walks `code/` and `include/` for every
`@sandbox_exempt` attribute and fails when its type has no matching row here,
when the operation list differs from the attribute, or when the row has no
named test that exercises the exempt type and a denial for a nearby unlisted
handle. The full suite runs this gate as the `sandbox_exempt_gate` test.

| Type | Allowed operations | Why | Test name |
|---|---|---|---|
| `libAether::TL::String` | `private_buffer`, `null`, `malloc`, `realloc`, `calloc` | Owns a private byte buffer; constructors, append/grow and view helpers need its buffer, null checks and C allocation results | `env_sandbox_exempt_aetherc`, `w10_sbx_string_exempt`, `w10_sbx_unlisted_deny` |

- A new handle type declares its exemption in one place in the library: an
  `@sandbox_exempt: ["op", ...];` attribute immediately before its type
  declaration. The compiler uses only that attribute, recognizes it only on
  `libAether::` types, and grants nothing when the attribute is absent.
- Allowed operation names are `private_buffer` (pointer work inside the type's
  own methods), `null` (a null literal used internally), and the extern C
  allocation function names (`malloc`, `realloc`, `calloc`) whose pointer
  result the handle may accept. An operation not listed is denied as usual.

### Decided (wave 5)

#### Include cycles

- A cycle of `@static_include` edges is a hard error `E3005`. The message lists
  every file in the cycle in order (`a.xpp -> b.xpp -> a.xpp`).
- The loader must not loop, skip silently or crash. A diamond of includes is not
  a cycle and remains legal.
- The standard library must not contain an include cycle.

### Accepted limitations

- **Lifetime escape stays open on purpose (decided wave 5).** Sandboxed handles
  and `&` have no lifetime analysis. The sandbox does not track escape of a
  pointer or handle out of a sandboxed call, and callers must not rely on such
  escape being rejected. This item is removed from the defect case list and is
  an accepted limitation, not an open bug. Do not add a probabilistic check.

### Per-symbol rules (forced block traits)

- A symbol can carry forced block traits that the caller cannot avoid:

```xpp
env.add_symbol<SomeSymbol, [safe]>();
```

- The second comptime parameter is a list of required block traits. Every use of the symbol must be inside those traits, no matter what the caller writes.
- This is the extension point for more per-symbol safety rules later.

### Things to enforce for the first version

These were reviewed and answered "yes for now" by AbsoluteGoddus. They can change later.

1. Wildcard matching: `_` matches any comptime argument. Matching works on the canonical instantiated form. Define what `_` matches for type parameters too (for example `Foo<_, u32>` covers every `Foo<T, u32>`).
2. Reachability: a given symbol drags in whatever its own code calls. User code can only reach symbols by calling what it was given, never by naming or reflecting on something not granted. Resolve names inside a library symbol in that symbol's own scope, not against the caller's allowlist.
3. Directory paths: resolve `..`, absolute paths, drive letters, symlinks, junctions and Windows case rules. A directory capability covers only its tree.
4. Pointers: `&` is the only pointer operation for user code. Check every other source: integer-to-pointer casts, `null`, returns from `extern("C")`, function pointers, closures capturing `&`, strings and arrays, and pointers inside structs handed to the sandbox. An `&` reference must not let a pointer outlive the sandboxed call.
5. Forced block traits: one meaning everywhere. The caller must be in that trait when calling the symbol. Aliases, wrappers, operators and `operator.` do not bypass it. It composes with the existing `safe` blocks and `lax proof` rules in `spec/safety-and-contracts.md`.
6. Comptime is still code: the same map applies during comptime runs, including `@static_include` reads while loading. Comptime functions that were allowed must not reach files, time, environment or host state outside the map.
7. Printing, stdio, command-line arguments, environment variables and the current directory: decide whether each is free or needs a symbol. Default to needing a symbol.
8. Limits stay separate from capabilities: steps, depth, memory, output, and maybe a wall clock. A spawned thread must not dodge the step limit or deadlock the environment.
9. The environment is immutable or copyable. A child can only be a subset of its parent. Binding values into a session follows the same rules, since a binding can carry a capability.
10. Bad access gives a clear diagnostic that names the symbol and the pattern that would allow it.

## Open

- How the API spells "make this available" for each stage: one environment used for parse, analyze, comptime, run and sessions, or separate ones per stage.
- Whether per-member selection is needed (a method of a class rather than the whole class).
- What happens to `Limits`: keep `catpp::Limits` as a struct next to `Environment`, or fold it into the environment.
- How the CLI gets full access: an `Environment` preset, or its current full setup ported as is.
- How the LSP gets its access; it should need very little beyond parsing and reading workspace files.
- Whether `libAether::Sandbox::Pointer` and `AllowDirectory` ship in this task or only the hooks for them.
- `extern("C")` flag name.

## Implementation decisions (first pass: steps 1 and 2)

These choices fill the Open items for the first pass. Later sections record steps 3, 4, 5, 7, 8 and 9; the pointer and lifetime items at lines 204-210 remain open.

- **One Environment for all stages.** `catpp::Environment` is passed to parse, load, analyze, comptime, run and session creation. There are no per-stage environments yet. `catpp::Environment()` is default-deny. AetherC zero-initialises plain local declarations without calling a constructor, so public methods lazily call `ensure()`; user-set fields (flags, limits, patterns) are kept.
- **Limits stay separate.** `catpp::Limits` stays a struct next to `Environment`; `limits_default()` and `limits_full()` are presets. Limits are copied into the interpreter `Runtime`, not capability patterns.
- **CLI full access.** `catpp::environment_full()` is the one full preset (`unrestricted`, `allow_extern_c`, wide limits, no output capture). The CLI uses it with `env.attach(a)`. The old `Sandbox`, `Options`, `options_safe()` and `options_full()` are removed.
- **LSP access.** Query parsing uses a fresh default-deny `Environment` and `env.attach(a)`. Raw `parse` only builds the AST; it does not enforce extern rules or read files. `load_source`/`load`/`load_includes` enforce capabilities, so the LSP parser stays clean while loaded programs are checked.
- **Per-member selection.** A type pattern (`memo::Box`) makes the type and all its methods available. A method can also be named explicitly (`memo::Box::get`). Constructors and struct literals need a type pattern. A pattern with no `<...>` matches every comptime instantiation of that symbol.
- **Canonical matching and `_`.** Pattern and symbol text is canonicalised: whitespace removed, names qualified when resolvable, nested arguments recursive, function types kept as `ret(arg,...)`, string literals kept verbatim. `_` matches one whole comptime argument (type, value or string), including nested arguments; `Foo<_, u32>` matches every `Foo<T, u32>`. Value arguments are compared as text (`4`, `true`, string literals). `type_name<T>()` is a small builtin in the interpreter and AetherC that returns the source TypeArg text; the API method `make_symbol_available<T>()` passes it to `allow_pattern("...")`.
- **`extern("C")` flag name.** The field is `allow_extern_c` (default false). When false, `load_source`/`load_includes` reject `extern("C")` blocks, standalone extern functions and `@c_include` attributes with a diagnostic that names `allow_extern_c`; `router_extern` checks the same flag defensively at run time.
- **File capabilities and `AllowDirectory`.** `libAether::Sandbox::AllowDirectory` is not declared as a real type yet. The hook is real: any allowed pattern containing `AllowDirectory<"dir", ...>` is read by the file policy. `read_text`, `write_text`, `load`, `@static_include` reads and `apex_file` all use it; a fresh environment denies files. Paths are normalised lexically (`.`, `..`, slash/backslash, drive prefix) and compared ASCII case-insensitively with a path-boundary check. Wave 15 adds `catpp_real_path` on Windows: both the requested path and each allowed directory are resolved through `GetFinalPathNameByHandleW`, which follows symlinks and junctions, strips `\\?\`, normalises drive letters and trailing components, and resolves the deepest existing ancestor for a missing path. `..` chains and junction escapes are denied; tests are in `tests/env_policy_aetherc` and stress `w15_sbx_path_*`.
- **Diagnostics.** Bad symbol access reports code 10020 with `symbol \`...\` is not available in this environment; allow it with make_symbol_available<...>()`. Bad extern access reports code 10021 naming `allow_extern_c`. Bad file access reports code 10022 naming the path and an `AllowDirectory` suggestion. Comptime wrappers append the policy message instead of hiding it.
- **Reachability and privilege.** Only an unprivileged call is checked against the pattern list. An allowed symbol's body runs privileged, so direct callees in its own scope are reachable; privilege is restored when it returns. The root `main` runs restricted (the entry itself is skipped). Wave 15 hardens callbacks: function values and closures record the privilege at creation, and a call runs privileged only when both the caller and the creation site are privileged. Spawned threads also keep their own step budget (`ThreadRec.steps`) and save/restore the parent budget; a thread cannot dodge `limits.max_steps`. Tests are in `tests/env_policy_aetherc`, `api_selftest`, and stress `w15_sbx_callback_*` and `w15_sbx_thread_step`.
- **Copying and sessions.** `Environment` is a plain copyable value; adding a pattern allocates a new array, so earlier copies keep their old list. Sessions snapshot the Environment into the interpreter `Runtime` at creation and follow the same call checks. `child()`/subset removal is implemented (wave 14). Wave 15 gives the host `Value` an opaque handle form (`is_handle`, `handle`) for struct/pointer capability values while keeping the scalar forms; a capability can be bound into a session and its fields read back. Tests are in `api_selftest` and stress `w15_host_api_cap_binding_c`.
- **Stubbed in this pass.** `libAether::Sandbox::Pointer` does not exist; pointer source checks (item 4) are not implemented. `env.add_symbol<Symbol, [traits]>()` does not exist; only the generic kind-check hook reserves the name for pattern arguments (item 5). Forced block traits and comptime running of arbitrary host state beyond `apex_file`/includes are also remaining.

## Implementation decisions (second pass: steps 3 and 4)

Steps 3 (forced block traits) and 4 (pointer checks) are now implemented. The earlier stubs for `libAether::Sandbox::Pointer`, `env.add_symbol<Symbol, [traits]>()`, forced block traits and pointer source checks are replaced by the choices below. Items 5-9 and the rest of item 4 stay open.

### Forced block traits (step 3)

- **Syntax.** Blocks are `safe { ... }` and `lax proof("reason") { ... };` (the reason is stored in the block's `text`), accepted as statements and as top-level items. A leading `safe` is accepted on functions, methods, constructors, structs, classes, modules and namespaces. The parser stores two new AST flags, `NodeFlags.is_safe` and `NodeFlags.is_proof`, and `safe` is a keyword token. Trait lists use `[safe]` or `[safe, lax]`; both generic argument splitters track `[]` depth so the list stays one comptime `TypeArg`.
- **Trait bits.** Bit 0 is `safe`; bit 1 is `lax proof`. Accepted names are `safe`, `lax`, `lax proof` and `lax_proof`; an unknown trait name is never held. `lax proof` adds bit 1 and keeps an enclosing `safe`; a top-level `lax proof` does not hold `safe`. Blocks add their bits while they run and restore the old bits when they leave.
- **API and storage.** `Environment.add_symbol<T: type, Traits: type>()` calls `allow_pattern_traits(type_name<T>(), type_name<Traits>())`. `Environment` now has a `required_traits` array parallel to `patterns`; `allow_pattern` and `make_symbol_available` store an empty rule. Value copies of `Environment` keep their old arrays. `Runtime` and `Interp` carry `policy_required_traits`.
- **Matching and privilege.** Every pattern that matches a call (full symbol or method type) contributes its required traits; the caller must hold all of them. Forced trait checks apply even when `policy_privileged` is true inside an allowed symbol. A callee body runs with its own declared traits (`pol_node_traits` walks the function node and its parents for `safe`/`lax proof` flags), not the caller's, and restores the caller's traits on exit. Therefore a wrapper, `using` alias, member/free operator, `operator.`, method pattern or constructor call cannot bypass a forced trait, and a symbol reached through an allowed wrapper checks the wrapper's own trait set.
- **Canonical names.** Program types now store both their short name and qualified name (`TypeEntry.qname`), so a type pattern still matches when a constructor shares the type's short name. Canonicalisation keeps operator punctuation after `operator` (`operator+`, `operator.`, `operator->`, `operator[]`, `operator()`), so method and operator patterns match. The compiler-generated hidden field-name argument of `operator.` is exempt from the string-to-pointer check because it is metadata, not a user pointer source.
- **Diagnostic.** Code 10023 reports: `symbol \`...\` requires block trait \`...\`, which the caller does not hold; call it inside that block trait or allow it with add_symbol<..., [...]>()`. It names the canonical symbol, the first missing trait and the required-trait pattern.

### Pointers (step 4)

- **Wrapper type.** `libAether::Sandbox::Pointer<T: type>` is a real generic struct in `include/libAether/Sandbox/Pointer.xpp` with `public: T* value;`; the root `include/libAether/v0.xpp` and `include/apex.xpp` layout keeps sandbox types in `include/libAether/Sandbox/Pointer.xpp`. The accepted form is aggregate initialisation `libAether::Sandbox::Pointer<T> { .value = &obj }`. Interpreted code still needs an `AllowDirectory` read capability for the include file and a type pattern for the `Pointer` type.
- **Enforcement.** Pointer checks run whenever `policy_on` is true. A scoped `policy_pointer_ok` counter allows `&` only while filling a pointer field of `libAether::Sandbox::Pointer`. Checks run in declaration, parameter and return coercion, casts, unary `&`, lambdas, `extern("C")` calls, `NullLit`, default struct values, struct initializers and constructors, and pointer field initialisation. Function-pointer types and structs with pointer or function-pointer fields are detected with the type-text and field helpers. File content returned by the host builtin `apex_file` is marked as trusted host data and is not treated as a user string-pointer source, so `comptime c8* Txt = apex_file("data.txt")` still works under an `AllowDirectory` capability.
- **Diagnostic.** Code 10024 reports: `pointer source \`<source>\` is not allowed in a sandbox; only \`&\` into libAether::Sandbox::Pointer is allowed`. The `<source>` names are: `address-of outside libAether::Sandbox::Pointer` (raw `&`), `integer-to-pointer cast`, `null`, `return from extern("C")`, `function pointer`, `closure capture &`, `string or array as pointer`, and `pointer in struct`.
- **Stubbed or not checkable in this version.**
  - **Lifetime and escape of `&`.** There is no lifetime analysis yet. Interpreter value cells live in the arena and never invalidate, and the host API `Value` carries only int, float and string, so a pointer cannot escape through return values or host bindings. Checking that an `&` does not outlive its sandboxed call (item 4) remains open.
  - **Pointers in structs handed from host or pre-existing state.** The host API cannot create or bind struct or pointer values, so only interpreter-created structs are checked. Injecting an already-built struct with pointer fields has no API path in this version.
  - **Extern functions returning structs with pointer fields.** Interpreter `router_extern` only supports scalar/string results, so those cannot be checked; pointer and function-pointer return types are rejected.
  - **`Pointer(&x)` constructor-call syntax.** Wave 14 reviewed this item: the spec does not define constructor-call semantics, so aggregate `.value = &x` stays the accepted form and this remains open. Reading `p.value` into another raw pointer is rejected by coercion, but raw dereference or arithmetic through the public `value` field is not restricted further in this version.
  - **Library handle structs (wave 4).** A `libAether` struct whose pointer fields are all private is a handle: it is allowed as a value, but converting it to a pointer is denied as `handle as pointer`. A handle that outlives the sandboxed call stays open with the `&` lifetime rule.
  - **Nested pointer fields.** Wave 14 reviewed this item: the spec does not define recursive field checks or a host path for nested pointer structs, so it stays open. Constructing the inner struct is already rejected as `pointer in struct`.
  - **Closed by wave 15.** Symlink/junction resolution and full Windows path rules (item 3); thread step-limit integration (item 8); capability values in session bindings (part of item 9); callback hardening for non-capturing lambdas crossing out of a privileged body (item 2). The remaining items at lines 204-210 are still open.

## Implementation decisions (third pass: wave 14, capabilities and children)

- **Declared stdio/argv/env/cwd capabilities (item 7).** Each defaults to needing a symbol. The patterns are `libAether::Sandbox::AllowStdio`, `AllowArgv`, `AllowEnv` and `AllowCwd`, installed with `make_symbol_available<...>()` or `allow_pattern("...")`. Matching is on a whole identifier inside a pattern. A restricted environment denies without the pattern: stdio (`print`/`printf`/`puts`) reports `R1025`, a `main` with parameters reports `R1026`, `getenv` reports `R1027`, and `getcwd` reports `R1028`. The CLI full preset is unrestricted and does not need patterns. The interpreter routes `getenv`/`getcwd` through the same checks. Both the interpreter host run and the AetherC host `Environment` test use the same runtime code and diagnostics.
- **Comptime host-state confinement (item 6).** Comptime `host_lex` and `host_parse` only transform the source string passed to them; `apex_file` and `@static_include` reads use the `AllowDirectory` file map. Any extern call made during comptime goes through the same `allow_extern_c` and capability checks, so `getenv`/`getcwd` cannot escape the environment. There is no clock, environment or working-directory builtin in comptime without a declared capability. The remaining file-system hardening (symlink/junction and full Windows rules) stays with item 3.
- **Child environments and subsets (item 9).** `Environment.child()` returns a copy with the parent's limits, flags and capability patterns and marks it as derived. A derived child can remove an exact pattern with `remove_pattern("pattern")`, but `make_symbol_available`/`allow_pattern` cannot add a capability, so a child is always a subset of its parent. Copies keep independent pattern arrays. Binding a host value into a session cannot carry a capability because the host `Value` has no struct or pointer form; that part stays open.

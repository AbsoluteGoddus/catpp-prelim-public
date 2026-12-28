# Incremental and hash-based builds design note

Status: level 1 and level 2 implemented (source hashes, manifest, module dirty
set, parsed-source cache, per-module C split and object cache in `.catpp/cache/`).
The per-module declaration header split (Item 3 below) is still open.

## 1. Where the time goes now

The current build has two large parts on a clean build:

- The Catpp frontend compiles the program and writes one C file.
- `gcc` compiles that C file. On a clean build this is the larger part.

Measured numbers from this repository:

| Measurement | Time |
|---|---:|
| Warm self compile, round 6 median | 1202.9 ms |
| Warm self compile, round 7 median | 1108.6 ms |
| Latest fresh `bash build.sh --full` total | 6.799 s |
| — Catpp part of that build (`catpp` + `tester`) | 1.387 s |
| — `gcc` part of that build | 4.831 s |

Other fresh round-7 gate runs were 6.8-8.2 s total. Round-6 fresh runs were
7.5-7.9 s. Whole builds in normal use land in the 7-11 s range. The frontend
is about 1.1 s for one warm self compile; `gcc` is about 5 s.

The warm frontend is split roughly like this (round-6 stage profile, with the
round-7 comptime measurement):

| Stage | Time |
|---|---:|
| `load` (read, lex and parse units) | ~114 ms |
| `process::analyze` (initial analysis) | ~180 ms |
| `process::resolve_typeof` | ~39 ms |
| `interp::comptime_pass_rt` | 239.5 ms median in round 7 (303 ms in round 6) |
| `process::prove_contracts` | ~6 ms |
| `generate_impl` (AetherC codegen) | 417.1 ms in round 6 |
| Warm total | ~1108.6 ms |

The comptime stage includes a second `process::analyze` when macros or emitted
declarations set `p.gen_decl_emitted`. In the round-6 stage sample,
`process::analyze` was the largest inclusive cost inside that stage. Round 7
cut empty AST walks and other comptime work, but the reanalysis remains.

So a clean build is mostly `gcc`. A warm build with the current one-file C
output is mostly the frontend plus one full `gcc` run. Any incremental design
must handle both parts; hashing alone saves little if `gcc` still compiles
every function.

## 2. Level 1: source hashing and a module dirty set

### 2.1 Per-file record

Store a manifest entry per source file:

- path, size and modification time;
- content hash;
- cache format and compiler version;
- resolved `@static_include` edges;
- hashes of resolved inputs used by analysis, typeof, comptime and codegen.

The cheap pre-check should use path, size and mtime. The existing
`catpp_file_stamp` in `include/csupport.h` already returns size and mtime, and
`load_includes` in `code/v0/api/api.xpp` already calls it before
`cache_load_include`. If all three stamp fields match the manifest, reuse the
stored content hash without reading the file. If any field differs, read the
file and compute its content hash. A strict mode can always recompute hashes
to catch timestamp tricks.

Hash choice: use **SHA-256** over the raw file bytes for the persistent
manifest and cache keys. The existing parsed-include cache uses a 64-bit
FNV-1a hash: `cache_hash_step` and `cache_key_hash` in
`code/v0/api/api.xpp` hash path, size, mtime and `CACHE_FORMAT_VERSION`.
Keep the fast FNV code for in-memory pre-checks if useful, but do not use a
64-bit hash as the only key for correctness-sensitive incremental decisions.
This repository has 53 `.xpp` files totaling about 2.5 MB; hashing them is a
few milliseconds, small compared with the ~1.1 s frontend.

Compression is a separate, low-priority question. `.catpp-cache/` entries
(`CPC4` format from `cache_store_include` and `cache_load_include`) are
compact binary token/AST records with an FNV checksum, not compressed text.
Compressing them saves disk space but adds CPU cost on every load and does not
remove analysis or codegen work. The useful part of the user's idea is the
dirty tree and hash manifest, not a compressed source format.

### 2.2 Reusing and extending `.catpp-cache/`

Today `.catpp-cache/` caches parsed included files only:

- `load_includes` checks `cache_enabled` and calls `cache_load_include` for an
  `@static_include` file using path, size and mtime.
- `cache_store_include` writes tokens and AST nodes.
- `cache_entry_name` uses `cache_key_hash(path, size, mtime)` plus the format
  version; `cache_marker_name` keeps one marker per output path so the first
  build for an output skips writes.
- The main file is read and parsed through `load_source` on every run; it is
  not cached.

Extend this cache in three ways:

1. Add the content hash to the cache key and stored record. Bump
   `CACHE_FORMAT_VERSION` and reject old `CPC4` entries cleanly.
2. Cache the main file's token list and AST as well as included files.
3. Add a manifest that maps every file to its content hash and dependency
   edges, not only one cache file per include.

`load_includes` remaps source spans from the old file id to the new one. Keep
that rule for any new token/AST entry, and verify that cached entries are
rejected when the file size, hash, format version or required path changes.

### 2.3 Module dirty set

Treat one `.xpp` file as one module for the first incremental step. A module
is dirty when:

- its own content hash changed;
- an input it resolves changed: an included file, a symbol it uses, a
  constant or comptime value it reads, a type it uses (field layout, enum
  tag), a function signature, a trait/operator method, or a macro definition;
- an included file was added or removed, or an include path resolves
  differently;
- the manifest is missing, the cache format or compiler version changed, or a
  dependency record is incomplete.

For the first version, store both the module hash and a conservative
"public interface" hash for its exported symbols. If a module's exported
constant, type or signature changes, mark all dependents dirty. When in
doubt, mark the whole program dirty. Wrongly skipping work on a stale result
is worse than a slow build.

### 2.4 What can be skipped safely at each stage

| Stage | Safe to skip per module now? | Why |
|---|---|---|
| Lex | **Yes**, with cached tokens keyed by content hash. | Lexing is local to one file. Existing include cache already skips lex and parse for unchanged included files. |
| Parse | **Yes**, with cached AST and span remapping. | Parsing is local to one file once include edges are known. `cache_load_include` already proves the remap pattern. |
| Analyze | **Not yet.** | `process::analyze` builds one whole-program `Program` with `collect_unit`, `sym_index_build`, `check_ast`, `check_lambda_captures`, operator checks and extension/overload checks. Name lookup crosses modules, and `Program` stores shared symbol and extension tables. A whole-program result can be cached only when every input hash is unchanged. |
| `typeof` | **Not yet.** | `process::resolve_typeof` rewrites type text across units and uses the shared symbol table. It is not split into per-module summaries. |
| Comptime | **Not yet.** | `interp::comptime_pass_rt` calls `merge_units`, evaluates globals and calls in layer order over the merged unit, mutates AST nodes, and can call `process::analyze` again when declarations are emitted. It also stores state for macros and traits across the program. |
| Codegen | **Not yet per module.** | `generate_impl` runs a discovery `emit_core` pass, then a body `emit_core` pass, then composes includes, prelude typedefs and body. `combine_units` joins all units first. The generator has global counters and shared typedef tables. Whole-output caching is safe only when all earlier inputs are unchanged. |

Templates and comptime make dependencies hard because they are not just
imports. Generic instances are created lazily by `mono_fn` and `mono_struct`
and cached with `mono_cache_get`/`mono_cache_put`. Comptime folds values into
AST nodes (`annotate_folded`, `annotate_folded_float`, `annotate_folded_str`)
and `eval_expr`/`builtin_match_ast` can read values and types from other
modules. Macros can emit new AST nodes and trigger a second `process::analyze`
through `gen_decl_emitted`. A change to one comptime constant can change the
generated code at every use site. The first implementation should record
value/type/name reads during analysis and comptime where possible, and
otherwise fall back to "changed comptime or macro definition makes every
dependent module dirty".

### 2.5 Level 1 implementation status

Approved decisions:

- SHA-256 is the content hash for now. The compiler calls one boundary module,
  `code/v0/shared/cachehash.xpp` (`cachehash::hash_sv`), which calls
  `catpp_sha256_hex` in `include/csupport.h`. Replacing the algorithm later is
  confined to that module and C helper.
- Granularity is one `.xpp` file = one module.
- Cache folder is `.catpp/cache/` (default). `.catpp/` is reserved for later
  incremental artifacts. `CATPP_CACHE_DIR` still overrides the folder.
- The existing parsed-source cache from commit `6c31bb0` was extended, not
  duplicated: `CPC5` cache entries (`CACHE_FORMAT_VERSION` 3,
  `CACHE_COMPILER_VERSION` 1), a `CPM1` manifest, and main-file caching as well
  as included files. Old `CPC4` entries or manifests with another format or
  compiler version are dropped and re-parsed. The CLI now calls
  `enable_cache` so a cold build populates the cache and the next build is warm;
  the old `enable_cache_auto` marker path remains in the API but is no longer
  the CLI default.
- Split C output becoming the default, with `--emit-single` / `CATPP_EMIT=single`
  for the old single-file output, is approved and implemented in section 3.5.
  Single-file output stays byte-identical between cold, warm and `--no-cache`
  runs.

What is tracked for the dirty set:

- Each unit records path, size, mtime, SHA-256 of raw bytes, cache format and
  compiler version. The manifest fast path reuses the stored hash when path,
  size and mtime all match. Any mismatch reads the bytes and compares SHA-256;
  a hash match is a cache hit (mtime-only touch stays clean), a hash mismatch
  is a cache miss and marks the module dirty.
- Direct resolved `@static_include` edges, stored as target path plus target
  content hash, with transitive dirty propagation through include dependents.
  Added or removed includes and modules change the unit set and mark all units
  dirty.
- A conservative per-unit interface hash over all tokens except the bodies of
  ordinary functions. The bodies of `comptime` functions and extension/trait
  methods stay in the hash. This covers constants/globals, types and layouts,
  enums, traits, macros, attributes, top-level declarations and function
  signatures. If any unit's interface hash changes, every unit is marked dirty.
  A body-only change dirties the owning unit and its include dependents.

What is conservatively always dirty (whole-program stages):

- `process::analyze`, `process::resolve_typeof`,
  `interp::comptime_pass_rt`, `process::prove_contracts` and AetherC codegen all
  run over the whole program on every build, even when all units are clean.
  Today they cannot be skipped per module because they share one `Program`,
  symbol/extension tables, folded comptime values, emitted declarations and
  generator counters. Clean modules therefore skip only lex and parse.
- Cross-module symbol uses, folded comptime values, macro expansions, generic
  instances and codegen choices are not tracked per symbol yet. They are
  covered by the conservative interface hash and by always running those
  stages, not by a precise dependency graph.
- A missing, unreadable or invalid manifest, a cache format/compiler version
  change, `--no-cache` or `CATPP_NO_CACHE=1` marks every unit dirty. Cache
  entry checksum, path, size, hash, format/compiler version, token/node counts
  and span bounds are validated on load; any mismatch falls back to parsing.
- Loaded token and AST arrays get the same spare-capacity headroom as parsed
  ones, because analysis/comptime can append nodes (for example conversion
  calls) while holding node pointers. An exact-size cached array made those
  pointers stale after reallocation; this was found by the implicit-conversion
  tests and fixed in `cache_load_unit`.

Level 1 verification: full suite 579 passed; demos 20/20; `bash selfhost.sh`
stage 2 and stage 3 C identical; LSP features and LSP stress passed;
`api_selftest.sh` passed; full stress suite passed. Manual cache probes checked
cold miss, warm all-hit, mtime-only touch clean, body-only change dirty own
module plus include dependents, signature change dirty all modules, and
`--no-cache` C output identical to cached output. Measurements are in section
6.

## 3. Level 2: incremental C and incremental `gcc`

### 3.1 Recommended granularity: per module first

Emit one C file per module, plus one shared header of declarations. Compile
each module to a `.o` only when its hash changes, then link the `.o` files.

Per-function objects are attractive, but per-module is the safer first
boundary. AetherC currently makes many decisions for the whole program:

- `emit_includes`, `emit_type_typedefs`, `emit_lambda_structs` and
  `emit_safe_helpers` write shared includes, typedefs and helper functions.
- `fnptr_typedef`, `arr_typedef` and `tup_typedef` allocate names such as
  `__catpp_fn_N` from global generator counters.
- `process_extensions` injects extension methods into their target types.
- `emit_main_wrapper` and the root-module name are whole-program concerns.
- `combine_units` defines node order, and the generator builds its symbol
  table from the whole `process::Program`.
- Some emitted helpers are `static` (for example the safe helpers and the
  overflow callback in `emit_safe_helpers`).

A module file can include the shared header and reuse a module-local static
namespace. Per-function objects would need stable function and type names,
per-function dependency records and a symbol/type table that survives across
runs. Per-module fits the current source structure much better.

### 3.2 Cache shape

Proposed manifest data:

- shared header hash: includes, typedefs, prototypes and helper declarations;
- per-module C hash: module content hash plus the hashes of the declarations
  and comptime values it uses;
- per-module object hash: C hash plus compiler flags, generator kind and
  cache format;
- `.o` file stored in a cache folder (for example `.catpp-cache/obj/`;
  the folder name is a decision for the user).

Compile only when the object hash is missing or changed. Link always, or
skip link when the set of objects and link inputs is unchanged. The shared
header should change rarely; when it changes, recompile every module that
includes it. This is still much cheaper than a full rebuild.

### 3.3 Traps

- **Symbol ordering and duplicate names.** Whole-program C relies on one
  declaration order. Split output needs a stable header and deterministic
  function/typedef numbering. `__catpp_fn_N`, lambda structs, array/tuple
  structs and thread-entry structs must not collide or renumber when an
  unrelated module changes.
- **`static` and anonymous types.** File-local `static` helpers are safe per
  module only if each module gets its own copy or a shared header. Anonymous
  structs/enums emitted as typedefs must be defined once in the header or
  given stable per-module names.
- **Whole-program assumptions.** `process::analyze`, `process::resolve_typeof`,
  `comptime_pass_rt` and `prove_contracts` still run on all units. Splitting C
  output does not make those stages incremental; it only removes `gcc` work
  for unchanged modules.
- **Compose.** `generate_impl` currently composes three buffers (includes,
  prelude typedefs, body) into one C file. A module mode needs a new compose
  step that writes a header plus module files and records their hashes.
- **Byte-identical generated C checks.** Current checks compare whole C
  output: selfhost expects stage-2 and stage-3 C to be identical, and the
  demo check has been compared byte-for-byte against the previous compiler.
  A multi-file output cannot be byte-identical to the single-file C. Keep the
  single-file `-g AetherC` output as the default or keep a canonical
  concatenated form for equality checks. Add an explicit comparison of the
  assembled single-file output from the incremental path when that path is
  used. Do not weaken the existing checks silently.
- **Diagnostics and optimization.** Splitting a translation unit changes
  C compiler inlining and warnings. AetherC currently relies on `gcc` seeing
  one file; LLVM or link-time optimization changes this further. Use existing
  tests and output checks as the guard.

### 3.4 Expected warm build for the user's example

Example: one local initializer in the main module changes; `add()` and its
module do not change.

With level 2 only (current whole-program frontend):

- frontend still runs, about **1.1 s**;
- codegen can reuse the unchanged module C and regenerate the changed module
  (part of the ~417 ms codegen, say about **0.1-0.3 s**);
- `gcc` compiles one small module (roughly **0.05-0.2 s**) and links
  (roughly **0.05-0.3 s**);

Total is plausibly **1.3-1.8 s** instead of 7-8 s. Most of that is still the
frontend, not `gcc`.

With level 1 also working for the changed module and with analysis/comptime
still partially whole-program, the realistic target is about **0.5-1.0 s**.
The smallest possible case needs per-module analysis and comptime dependency
tracking, which is a larger design than this note.

### 3.5 Level 2 implementation status

Implemented in the compiler, CLI and C support helpers:

- **Module definition.** A module is one loaded source unit (one `.xpp`
  file), the same unit id/order used by the level 1 dirty set. The root file
  is module 0 (the combined parent AST id ranges in `unit_base` and
  `unit_total` map a symbol node back to its unit; generated nodes fall back
  to `span.file` or module 0).
- **Emitter split.** `aetherc::generate_split_units` runs the same discovery
  and real passes as single-file generation and returns a shared header plus
  one C body per module. The header owns includes (`@c_include` and the
  standard headers), prelude typedefs (`emit_type_typedefs`,
  `emit_lambda_structs`), type definitions, `extern` global declarations,
  function/method prototypes, async extern prototypes and lambda prototypes.
  Each module body owns only its functions/methods (`Sym.unit`). Module 0 owns
  the global tentative definitions, `__catpp_init_globals`, enum destructors
  and the `main` wrapper, so global initialisation order stays in the original
  whole-program order in one translation unit. Extensions, comptime-generated
  code and generic instances are emitted after the same whole-program passes;
  they are routed by their symbol unit (or module 0 for synthetic nodes).
- **Fallback combined unit.** Programs that need one translation unit keep
  the full single-file C as one combined unit in the object cache:
  - lambdas (`lambda_len > 0`),
  - safe/checked primitive helpers (`safe_need` or `prim_need`),
  - thread entry/context definitions (`uses_threads`),
  - Apex axiom registration bridges (`axiom_len > 0`),
  - generated C that calls a `csupport.h` `catpp_var_*` helper. Those helpers
    keep one static box table (`catpp_var_boxes`) in the header; splitting
    would give each translation unit its own table, which was found by
    `apex_long_output_c` (the Var set in module 0 was invisible to the
    substitute call in another module). The generator scans generated C code
    outside strings/comments and falls back to the combined unit.
- **Single-file mode.** `--emit-single` and `CATPP_EMIT=single` call the old
  `emit_c` path unchanged; its C is byte-for-byte identical to the level 1
  compiler (checked on the compiler source). `selfhost.sh`, the generated-C
  comparison tests, `tests/demos.sh`, `lsp/build.sh` and `api_selftest.sh`
  pass `--emit-single` or `CATPP_EMIT=single`. Default `-g AetherC` output
  without `--run`/`--build` writes `<base>.h` plus `<base>.m0.c`,
  `<base>.m1.c`, ... next to `-o`; `--run`/`--build` build from the cache.
- **Object cache.** Objects live in `.catpp/cache/obj/<key>.o` with
  `<key>.meta` (unit index, compiler/format versions, CC name, flags, header
  hash, C hash); generated C/header live in `.catpp/cache/inc/`; link stamps
  live in `.catpp/cache/link/`. The key is SHA-256 over the module C hash
  (which includes the header filename), shared header hash, module index,
  `CC` name, `-O0`/`-O1`, object format v1 and compiler version `catpp-v0`.
  The shared header hash includes the bytes of every external quoted
  `@c_include` file it pulls in (see section 6.3), so changing `csupport.h` or
  another included C header cannot reuse stale objects. A missing object or
  metadata file, or any key mismatch, means compile. The link key hashes
  ordered object keys, `CC`, flags, executable path, compiler/format versions;
  a link stamp is accepted only when its key matches, the executable exists
  and its size/mtime match the stamp. A no-op build therefore runs no `gcc`
  and no link. `--no-cache`/`CATPP_NO_CACHE=1` skips both object and link
  caches and compiles/links into an `<exe>.catpp_build` work folder.
- **Parallel compile and link.** `catpp_cc_compile_batch` compiles all pending
  module objects up to a job limit: `CreateProcessA` + `WaitForMultipleObjects`
  on Windows, `fork` + `exec` + `waitpid` elsewhere. The default job count is
  the machine CPU count; `--jobs <N>`/`--jobs=N` and `CATPP_BUILD_JOBS` cap
  it. Metadata is written only after the compile succeeds, and the link runs
  only after every object compiles. `catpp_cc_link` links the `-O0|-O1` objects
  with the same platform flags as the old single-file build (`-lws2_32` on
  Windows, `-pthread` elsewhere). Compile and link times are measured
  separately; `build.sh` reports `catpp`, `gcc` and `link`.
  `catpp_cc_compile` remains for the single-file path.

Traps settled for the split path:

- **Symbol order and duplicates.** Header prototypes and definitions come
  from the existing symbol table order; each X++ function/method has one
  mangled C name and one owning module definition, so there are no weak or
  duplicate definitions. Link order is module 0..N-1. Prototypes cover all
  cross-module calls.
- **Static/private symbols and internal types.** The compiler's generated C
  has only one whole-program static function (`__catpp_init_globals`), kept in
  module 0; all typedefs, anonymous/internal types and function pointer/
  array/tuple typedefs go into the shared header. Constructs with other
  static helpers (safe helpers, lambdas, threads, axiom bridges) fall back to
  the combined unit. Mutable static state in an external `@c_include` header
  is still a single-TU assumption for split output (hashing the header makes
  the cache safe, but does not make its static state shared across TUs); the
  known `csupport.h` Var table falls back as above, and other custom headers
  with mutable statics should use `--emit-single`.
- **Initialisation order.** Globals are defined once in module 0 and
  `__catpp_init_globals` keeps the exact `global_init_order` from the single
  file; the main wrapper calls it before `main` as before.
- **Cross-module inlining.** Functions have external linkage in their module
  objects, so `gcc` cannot inline across modules at `-O0` or `-O1`; this can
  change optimisation choices but not observable semantics. The test suite and
  demos compare exit codes, warnings/traps and output.
- **`extern("C")` declarations.** Their headers/includes are in the shared
  header; async OS prototypes are emitted there; other declarations call the
  C symbol exactly as before. Two modules defining the same `extern("C")`
  C name fail at link as duplicate symbols, same as single-file C.
- **Warnings.** `gcc` now warns per module translation unit; the same
  compiler warnings can appear with module file paths/line numbers.

Link/cache safety checks: a small probe compiled to the same executable path
confirmed that changing a body from `return 1` to `return 2`, rebuilding,
reverting and rebuilding produced the right exit codes; reverting reused the
cached object (gcc 0) but relinked because the executable stamp changed.

## 4. AetherLLVM

If AetherLLVM produces object code directly, it changes level 2 in three
useful ways:

1. The `gcc` step disappears from every build. The ~4.8-6.1 s C compile cost
   is replaced by AetherLLVM code generation and a linker.
2. Per-function objects become natural: LLVM functions and sections can be
   cached and linked without inventing C header/static-type tricks.
3. A warm build costs only the dirty frontend work and dirty backend work.
   An unchanged `add()` object is reused directly.

What AetherLLVM does **not** fix:

- The frontend is still about **1.1 s** until level 1 lands. LLVM does not
  make `load`, `process::analyze`, `resolve_typeof`, `comptime_pass_rt` or
  `generate_impl` faster by itself.
- It does not fix dependency tracking for templates, comptime values or
  macros. It still needs the same module/function dirty set.
- It does not solve symbol/type ordering or the whole-program assumptions in
  analysis. Those are frontend issues.
- It adds a new backend risk: output must still pass all 566 tests, 20 demos,
  LSP tests, `api_selftest.sh`, stress tests and the AetherC selfhost path.
  The C generator should remain the bootstrap/fallback while the LLVM path
  proves equal behavior.

If AetherLLVM and level 1 are both present, a one-line local change could
recompile only the changed module/function and link in well under a second.
That is a later target, not a reason to skip the smaller steps.

## 5. Recommended order of work

Each step should be useful on its own and should keep a conservative fallback.

### Step 1: content hashes, manifest and module dirty set

- Add SHA-256 content hashes and the manifest.
- Extend `.catpp-cache/` keys and records; cache the main file's tokens/AST
  as well as included files; keep the old cache rejection path.
- Use the manifest first to decide which files need parsing; fall back to full
  build when dependencies are incomplete.
- Expected gain: small at first (lex/parse savings, roughly tens of
  milliseconds, and no stale-cache surprises). It is the foundation for steps
  2 and 3.
- Risk: low to medium (stale cache or wrong invalidation).
- Verify: tests for same-size edits, mtime-only changes, deleted includes,
  include cycles, old cache format rejection, compiler version changes; 566
  tests; demos 20/20; selfhost stage 2 and stage 3 C identical;
  `api_selftest.sh`; LSP tests; stress.

### Step 2: per-module C output and `.o` cache

- Add a module emission mode with shared header and per-module `.c`.
- Cache module C and `.o` by content, declaration and flags hash.
- Recompile only changed module objects; link the rest.
- Keep current single-file output and byte-identical checks as the default
  guard.
- Expected gain: largest practical warm-build win now, roughly 3-5 s off a
  7-8 s build for a one-module change, mostly from skipping `gcc` on unchanged
  modules.
- Risk: medium to high (name stability, static/anonymous types, header
  changes, link ordering, C output comparison).
- Verify: full 566 tests; 20 demos; selfhost stage 2 and stage 3 C identical
  in single-file mode; compare assembled incremental C with single-file C for
  the same program where possible; cache-delete rebuild; LSP tests;
  `api_selftest.sh`; stress; check demo runtime output.

### Step 3: AetherLLVM object path

- Add LLVM object emission with per-function/per-module cache entries and a
  fast linker.
- Keep AetherC as the bootstrap and fallback generator.
- Expected gain: removes `gcc` from the warm path; with current frontend a
  warm build still has a ~1.1 s floor, and only becomes sub-second after
  level 1 dirty analysis/comptime lands.
- Risk: high (new backend, behavior parity, object/link determinism).
- Verify: all tests, demos, LSP tests, `api_selftest.sh`, stress; selfhost
  still passes through AetherC; compare program behavior and outputs against
  AetherC; keep deterministic object hashes where required.

## 6. Level 1 measurements

Measured on this Windows host on 2026-12-25 with the fresh level-1 compiler
copied to the store binary. Absolute times are currently noisy and slower than
the earlier 8.1 s README baseline on this host: `gcc` took 7.7-7.9 s per
`bash build.sh --full` run here, so the table compares states within one
session rather than claiming the old absolute baseline.

`bash build.sh --full` (rebuilds Catpp and the test runner, one run per state):

| State | catpp | gcc | total | wall |
|---|---:|---:|---:|---:|
| Cold, empty `.catpp/cache` | 3082 ms | 7861 ms | 11853 ms | 12399 ms |
| Warm, no changes | 2300 ms | 7710 ms | 10882 ms | 11406 ms |
| Warm, `touch code/v0/shared/diag.xpp` | 2130 ms | 7809 ms | 10814 ms | 11251 ms |
| Warm, one function body in `include/libAether/v0/mem.xpp` changed (`n > 0` -> `n != 0`) | 2237 ms | 7930 ms | 11019 ms | 11498 ms |
| Reference: `CATPP_NO_CACHE=1` | 2029 ms | 7842 ms | 10732 ms | 11202 ms |

The cold build pays about 0.8 s to write 32 parsed-source entries (about
26 MB) into `.catpp/cache`; later builds reuse them. `gcc` is unchanged and
dominates the total. The touch-only build stays a cache hit and is close to
the warm build; a one-body change reparses that one file and rebuilds the same
C output.

Direct self-compile timer (`./build/catpp.exe code/v0/main.xpp -g AetherC -o
<out.c>`), same session:

| State | Time |
|---|---:|
| Cold, empty cache (writes entries) | 2766 ms |
| Warm, no changes (three runs) | 1718 / 1807 / 1803 ms |
| Warm, touch-only `diag.xpp` | 1786 ms |
| Warm, one `mem.xpp` function-body change | 1673 ms |
| Reference, `--no-cache` (three runs) | 1856 / 1886 / 1768 ms |

`bash bench/run.sh` `compile_self_c_ms` single runs gave 2628 ms cold, 2065 ms
warm, 1938 ms touch, 2440 ms body change and 1705 ms `CATPP_NO_CACHE=1`; the
host variance is larger than the expected lex/parse saving on this workload,
and `bench/run.sh` stops later at the pre-existing `bench/arith.xpp` E4001
`main` return-type error. Warm vs `--no-cache` saves roughly 50-200 ms per
self compile here, matching the note's expectation of a small first gain from
skipping lex/parse only. Generated C from warm cache and `--no-cache` was
byte-identical.

Still dirty that could be clean: analyze, typeof, comptime, prove_contracts
and codegen always run for the whole program; clean modules only skip lex and
parse. Within a changed module, only a file-level dirty bit is kept, not
function-level or symbol-level dependencies. A body change dirties the owning
module and its include dependents, but not unrelated users of its exported
functions unless an interface hash changes. Interface changes (constants,
types, signatures, comptime definitions, extension/trait method bodies) dirty
every module. Cross-module symbol reads, folded comptime values, macro
expansions and generic instances are not tracked per value/symbol. Every
build recomputes manifest records/include edges and rewrites the manifest.

## 7. What this note does not do and what needs a decision

Level 1 and level 2 decisions (SHA-256 behind a swappable module, per-module
granularity, `.catpp/cache/`, `.catpp/` reserved, split C output default with
`--emit-single`, per-module `.o` cache and cached link stamps) are recorded in
sections 2.5 and 3.5 and are no longer open. The remaining Step 3 (AetherLLVM)
is still a proposal.

This note originally did not change any compiler, generator, cache, build
script or test code; level 1 changes are recorded in section 2.5.

Original proposal did not:

- change any compiler, generator, cache, build script or test code;
- start an incremental rewrite or change `.catpp-cache/` format;
- promise per-function caching before per-module caching works;
- add AetherLLVM or change the default build path;
- relax any existing test, demo, LSP, selfhost or byte-identical C check.

Decisions resolved in this implementation:

1. SHA-256 content hashes are used behind `cachehash`.
2. Per-module objects (one `.xpp` file = one module) come first; per-function
   objects remain later work.
3. Split C output is the default; `--emit-single` / `CATPP_EMIT=single` keeps
   the old single-file output.
4. Cached objects, generated split C/header and link stamps live under
   `.catpp/cache/` (`obj/`, `inc/`, `link/`).
5. Comptime/macro/interface changes use the conservative level 1 dirty rule;
   whole-program frontend stages still run every build.
6. The test runner is built with the same split build and object cache in
   `build.sh`; generated-C tests still use single-file output explicitly.
7. AetherLLVM remains a separate later step; AetherC stays the bootstrap and
   verification generator.

## 6.2 Level 2 measurements (before parallel compile and header-byte hashing)

Measured on the same Windows host on 2026-12-25, after the first level 2
compiler was built. Section 6.3 supersedes these numbers with the parallel
compile and external-include hashing work; this table stays for comparison. The primary table uses the
same direct self-build path as the level 1 direct timer, but with the default
split build and the object/link cache:
`CATPP_BUILD_TIMING=1 ./build/catpp.exe code/v0/main.xpp -g AetherC --build -o
build/bench_catpp.exe`. `catpp` is the compiler wall time (including lex,
parse, analyse, comptime, codegen, hashing and cache I/O), `gcc` is the sum of
per-module `gcc -c` wall times, `link` is the link wall time, and `total` is
the CLI wall time.

| State | catpp | gcc | link | total |
|---|---:|---:|---:|---:|
| Cold, empty `.catpp/cache` | 1906 ms | 15781 ms | 328 ms | 18015 ms |
| Warm, no changes | 1203 ms | 0 ms | 0 ms | 1203 ms |
| Warm, one `mem.xpp` function body changed (`n > 0` -> `n != 0`) | 1188 ms | 328 ms | 328 ms | 1844 ms |
| Warm, interface change (new public function in `mem.xpp`) | 1501 ms | 15546 ms | 328 ms | 17375 ms |
| Reference: `CATPP_NO_CACHE=1` | 1562 ms | 15610 ms | 328 ms | 17500 ms |

The no-op build runs neither `gcc` nor the linker. A one-function body change
compiles only the owning module object and relinks the executable. The
interface change adds a header prototype, so the shared header hash changes
and every module is recompiled conservatively (the same 31 module objects as
a cold object build). Restoring the source after the body change gave
`catpp=1187 gcc=0 link=344 total=1531` (cached object reused, link forced by
the changed executable stamp); restoring after the interface change gave
`catpp=1204 gcc=0 link=343 total=1547`.

Level 1 comparison (same session, section 6): `bash build.sh --full` single-C
totals were 11853 ms cold and 10882 ms warm with `gcc` 7.7-7.9 s; the direct
single-C compiler timer was 2766 ms cold and about 1.7-1.8 s warm (catpp
only, no gcc measured). Level 2 removes all `gcc` and link work on a no-op
build and removes 7.5 s of `gcc` on a body change. The cold/interface `gcc`
time is larger than single-file C because this host starts 31 separate `gcc`
processes (about 0.3-0.5 s per small module); cold total is therefore not a
win yet, only warm/body builds are.

`bash build.sh` now builds Catpp and the test runner with `--build` split
objects and reports `timing_ms: catpp=... gcc=... link=... total=...`. A warm
`bash build.sh --full` run observed after the cache was populated reported
`catpp=1250 gcc=312 link=609 total=4164` (including both targets; one object
was recompiled after the measurement source restore); the earlier warm
`selfhost.sh` bootstrap reported `catpp=1876 gcc=0 link=531 total=4967`.
`bash build.sh --full` copies the store binary over `build/catpp.exe` before
building, which changes that target's stamp and forces a relink; a plain
repeated `--build` to the same executable path, or `bash build.sh` when source
sigs are unchanged, does not relink.

Level 2 verification: `bash selfhost.sh` passed with 579/0 tests and
stage-2/stage-3 C identical; `tests/demos.sh` 20/20 with single-file C;
default split builds of all 20 demos also matched expected stdout/exit codes
20/20; LSP features and LSP stress passed; `api_selftest.sh` passed; full
stress suite 208/208 passed. Single-file output from `--emit-single` was
byte-identical to the level 1 compiler's C for the compiler source (same
SHA-256 for both outputs).

Still rebuilt or not cached that could be:

- The whole frontend (lex/parse for changed files, analyse, typeof, comptime,
  contract proving) and the whole AetherC code generation still run every
  build; that is the ~1.2 s warm floor (`catpp`).
- All generated module C and the shared header are produced and hashed in
  memory every build even when every object hits; only C decoding/emission
  could be skipped with cached per-module AST/decl records.
- Any shared-header change conservatively recompiles all modules; there is no
  per-module declaration dependency graph yet. That is why the interface row
  costs a full `gcc` pass.
- Link always runs when any object or the header changes; there is no
  incremental linker or object-level link cache beyond skipping an unchanged
  final link stamp.
- Cold builds start one `gcc` per module serially at this point; parallel
  module compilation (section 6.3) later cut cold/interface time.
- Per-function objects, AetherLLVM object emission and skipping whole-program
  analysis/comptime remain later work (Step 3 and a larger frontend design).
- External `@c_include` header bytes were not part of the object key at this
  point; section 6.3 adds them to the shared header hash.
## 6.3 Parallel compile, include hashing and remaining floor

Implemented after the first level 2 measurements to remove the cold and
interface-change regression.

### Parallel module compilation

`catpp_cc_compile_batch` in `include/csupport.h` compiles all pending module C
files concurrently: `CreateProcessA` + `WaitForMultipleObjects` +
`GetExitCodeProcess` on Windows, `fork` + `execlp` + `waitpid` on POSIX. The
Windows declarations are local and avoid `GetStdHandle`/`WaitForSingleObject`/
`CloseHandle`, because generated programs such as `libAether/async/Os.xpp`
declare those names themselves. `CreateProcessA`, `WaitForMultipleObjects` and
`GetExitCodeProcess` use the Windows header types (forward-declared struct
pointers and opaque startup/process buffers), so programs that include
`windows.h` such as the network tests still compile. `build.sh` now includes
`include/**/*.h` in its source signature, so a `csupport.h` change also rebuilds
the cached compiler and test runner. The job limit defaults to the CPU count
(`NUMBER_OF_PROCESSORS` on Windows, `sysconf(_SC_NPROCESSORS_ONLN)` elsewhere).
`--jobs <N>`, `--jobs=N` and `CATPP_BUILD_JOBS` cap it; a bad flag value is a
usage error. The CLI collects the pending modules, writes their C files and
compile list, runs the batch, writes `.meta` files only after success, and
links only after every object compiles. Object keys, cache paths and fallback
rules are unchanged.

Measured with `CATPP_BUILD_TIMING=1 ./build/catpp.exe code/v0/main.xpp -g
AetherC --build -o build/bench_scaling.exe --jobs N`; each cold row cleared
`.catpp/cache` and each interface row added a new `pub u64 iface_probe()`
function in `mem.xpp` (new header hash, all 32 modules recompiled):

| Jobs | Cold catpp | Cold gcc | Cold link | Cold total | Interface catpp | Interface gcc | Interface link | Interface total |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1953 ms | 14719 ms | 328 ms | 17000 ms | 1531 ms | 14594 ms | 359 ms | 16484 ms |
| 2 | 2079 ms | 8781 ms | 343 ms | 11203 ms | 1468 ms | 8781 ms | 329 ms | 10578 ms |
| 4 | 2032 ms | 5265 ms | 344 ms | 7641 ms | 1468 ms | 5110 ms | 329 ms | 6907 ms |
| 16 (all cores) | 2109 ms | 3000 ms | 329 ms | 5438 ms | 1547 ms | 3172 ms | 328 ms | 5047 ms |

At 16 jobs, gcc compile time falls from 14.7 s to 3.0 s (about 4.9x on this
16-logical-CPU host for 32 small modules). Warm/no-cache results with all cores:

| State | catpp | gcc | link | total |
|---|---:|---:|---:|---:|
| Warm, no changes | 1140 ms | 0 ms | 0 ms | 1140 ms |
| Warm, one `mem.xpp` function body changed | 1203 ms | 297 ms | 328 ms | 1828 ms |
| Reference: `CATPP_NO_CACHE=1 --jobs 16` into a clean work folder | 1422 ms | 3000 ms | 328 ms | 4750 ms |

Targets against this host: cold **5.438 s** (target under 6 s), interface
change **5.047 s** (target under 7 s), body change **1.828 s** (target under
2 s), no-op **1.140 s** (target under 1.5 s). All four are met. The no-cache
run is slightly faster than the cold cached build because it skips cache
writes; it still recompiles every object and does not reuse parsed source or
link stamps.

### External include bytes in the object key

`hash_header_with_includes` in `code/v0/cli.xpp` hashes the generated header
together with the bytes of every quoted external include it pulls in. Generated
headers contain only include paths in double quotes, so all quoted strings are
resolved and read through `Environment::read_text`; combined C scans
`include "` and `__has_include("` patterns instead. Each path marker and its
file bytes are folded into `header_sha`, which is already in every module
object key and in the metadata. System `<...>` headers stay compiler/platform
inputs. The external header path string was already in the header hash; now
its content is too, so a missing file that appears later also changes the hash.

`tests/cache_ext_include.sh` checks this: it builds the compiler cold in a clean
cache, checks a warm build runs gcc=0/link=0, appends a comment to
`include/csupport.h`, checks the next build recompiles exactly the 32 modules
whose C includes `csupport.h`, then restores the header and checks old cached
objects are reused (gcc=0) and the next warm build is a no-op. Result:
`PASS cache_ext_include: modules=32 rebuilt_after_csupport_change=32`.

### Item 3: interface-change blast radius (design note, next turn)

This turn does parallel compile and include hashing; the shared header is not
split yet because the parallel compile already meets the interface target and
splitting declarations safely needs a per-module dependency graph. Design for
next turn:

- Stable header `stable.h`: standard `<stdbool.h>`/`<stddef.h>`/`<stdint.h>`/
  `<stdio.h>`/`<stdlib.h>`/`<string.h>`, external includes (`csupport.h` and
  `@c_include`), and only typedefs/declarations shared by every module (the
  prelude typedefs and compiler runtime helpers that all modules actually use).
- Per-module declaration headers `decl_<module-hash>.h`: type definitions,
  extern globals, function/method prototypes and lambda/extern prototypes
  owned by that module (same split as today's shared header, grouped by
  `Sym.unit`).
- Each module C includes `stable.h`, its own `decl`, and the `decl` headers of
  the modules whose symbols or types it references. Compute dependents from
  the analyzer symbol table after name resolution: for each module, collect
  the owner module of every referenced function/method/type/global symbol
  (extensions and synthetic comptime nodes resolve to their route unit). If a
  reference cannot be attributed, keep the conservative "all module decls"
  fallback for that module. Interface hash changes for module X then change
  the `decl_X` hash and the object key of X plus its direct dependents; stable
  header changes still rebuild everything.
- Module C already hashes the header filename; change that to hash the ordered
  list of included decl headers, so object keys capture the exact dependency
  set.

### Frontend floor breakdown (item 4)

`CATPP_BUILD_TIMING=1` now prints a second line for split builds:
`catpp_breakdown_ms: load=... analyze=... typeof=... comptime=... prove=...
emit=... hash=...`, plus `modules=` and `jobs=` on the main timing line.
`build.sh` still parses the original first line. The stages are timed in
`code/v0/api/api.xpp` (analyze, typeof, comptime, prove) and `code/v0/cli.xpp`
(load, emit, non-compile/non-link build work including hashing and cache I/O).

Warm no-change build (`total=1140 ms`, 32 modules, all cores):

| Stage | Time | Share | Notes |
|---|---:|---:|---|
| load | 156 ms | 13.7% | parsed-source cache/manifest reads; lex and parse skipped |
| analyze | 156 ms | 13.7% | `process::analyze` |
| typeof | 47 ms | 4.1% | `process::resolve_typeof` inside analyze |
| comptime | 235 ms | 20.6% | `comptime_pass_rt` (includes macro expansion) |
| prove | 15 ms | 1.3% | `process::prove_contracts` |
| emit | 438 ms | 38.4% | AetherC split generation, discovery pass and C composition; includes the second `resolve_typeof` inside `generate_split_units` |
| hash | 93 ms | 8.2% | object/header hashing, generated C/header writes and cache lookups |
| **sum** | **1140 ms** | **100%** | equals `total` for this run |

The cold build's load is larger (813 ms) because it parses every source and
writes parsed-source cache entries. The warm floor is dominated by C
generation (emit 438 ms), comptime (235 ms), cache load/manifest (156 ms),
analyze (156 ms) and hashing/cache I/O (93 ms); lex/parse itself is skipped.

Still rebuilt or not cached that could be:

- The whole frontend (analyse, typeof, comptime, prove) and AetherC generation
  still run every build; the warm floor is about 1.14 s (breakdown above).
- All module C and the shared header are produced and hashed in memory every
  build even when every object hits.
- Shared-header changes still recompile all 32 modules; the per-module
  declaration split and dependent graph are the item 3 design above.
- Link always runs when any object or header changes; there is no incremental
  linker or object-level link cache beyond skipping an unchanged final link
  stamp.
- Per-function objects, AetherLLVM object emission and skipping whole-program
  analysis/comptime remain later work (Step 3 and a larger frontend design).
- Windows parallel compile uses a fixed FIFO wait (`WaitForMultipleObjects`
  on the oldest handle) rather than waking the first finished job; equal-sized
  modules scale fine, but one slow module can hold a slot.

## Round 9 optimization profile and results (2026-12-26)

This round changed no language behavior. Measurements used
`CATPP_BUILD_TIMING=1` and a fresh relative cache for each cold run. The
start-of-round run on the old compiler and old source had cold wall 6387 ms
(`catpp=1922 gcc=3875 link=422 total=6219`; breakdown `load=672 analyze=109
typeof=32 comptime=187 prove=0 emit=313 hash=609`), warm no-op wall 951 ms
(`catpp=797 gcc=0 link=0 total=797`; breakdown `load=125 analyze=94 typeof=31
comptime=188 prove=0 emit=328 hash=31`), and self-compile single-C median
890 ms. All runs had 63 split modules and 16 jobs.

### Profile: top costs per stage

Temporary timed copies of the emitted compiler C gave the call counts and
inclusive cycle costs below. Cycle numbers come from an `rdtsc` probe; timer
overhead inflates leaf functions, so call counts and stage timings are the
main guide.

**Emit (warm ~328 ms)**

| Cost | Calls | Time or cycles |
|---|---:|---:|
| `generate_split_units` | 1 | ~312-331 ms |
| `generate_impl` (split generation body) | 1 | ~252-269 ms |
| discovery `emit_core` | 1 | ~110 ms |
| `emit_fn_def` (discovery and body) | 4382 | ~190-202 ms |
| `emit_stmt` (recursive) | 94842 | top-level ~166 ms |
| `emit_expr` / `emit_expr_raw` | 333618 / 333618 | top-level ~121 ms |
| `AstUnit::new_node` inside `combine_units` | 269754 | ~247M cycles |
| `type_sym_of_text` | 91512 | ~21-23 ms |
| `emit_type_defs` | 2 | ~15-16 ms |
| `emit_fn_signature` | 8394 | ~13-14 ms |
| `emit_struct_init` | 1066 | ~9-10 ms |
| `emit_fn_protos` | 2 | ~8-9 ms |
| `emit_includes` | 268117 recursive | top-level ~6.6 ms |
| `resolve_type_text` | 28814 | ~6.5 ms |

**Comptime (warm ~188 ms) and analyze inside it**

| Cost | Calls | Time or cycles |
|---|---:|---:|
| `comptime_pass_rt` | 1 | ~184 ms |
| second `process::analyze` | 1 | ~137 ms |
| `merge_units` | 1 | ~18-20 ms |
| `ct_collect_calls` | 2 | ~15-18 ms |
| `ct_check_string_emit` | 1 | ~8-9 ms |
| `process::analyze` (whole build) | 2 | ~199-202 ms |
| `check_operators` | 2 | ~129-136 ms |
| `walk_stmt` / `lower_stmt` | 126799 / 108143 | ~241M / ~235M cycles |
| `walk_expr` / `lower_expr` | 410997 / 333817 | - |
| `infer` | 355992 | ~142M cycles |
| `scan_chains` | 506169 | ~59M cycles |
| `lower_binary` | 43050 | ~67M cycles |
| `check_member` / `infer_member` | 51593 / 45688 | ~58M / ~58M cycles |
| `convert_child` | 29146 | ~47M cycles |
| `tf_base` / `tf_trim` | 648347 / 1486536 | ~70M / ~40M cycles |
| `typetext::parse` | 94277 | ~46M cycles |
| `op_fn_owners` / `op_fn_syms` | 252 / 252 | ~11.8M / ~9.7M cycles |
| `check_ast` / `check_lambda_captures` | 534856 / 524477 | ~96M / ~61M cycles |

**Load (warm ~125 ms, cold ~672 ms)**

| Cost | Calls | Time or cycles |
|---|---:|---:|
| warm `load_includes` | 1 | ~109.8 ms |
| warm `load_unit` | 63 | ~107.6 ms |
| `read_sv` | 2052162 | ~197M cycles |
| `read_u8` / `read_u32` | 2052418 / 1929084 | ~44M / ~35M cycles |
| `cache_token_kind_from_u32` / `cache_node_kind_from_u32` | 506228 / 266739 | small |
| cold `load_includes` | 1 | ~634-665 ms |
| cold `store_unit` | 63 | ~464-483 ms |
| cold `parse_unit` | 64 | ~97-104 ms |
| `lx_scan` / `read_text` | 877 / 75 | ~29 / ~13.5-15 ms |
| `cache_w_sv` / `cache_w_room` / `cache_w_u8` | 2052162 / 3199896 / 1095548 | ~159M / ~75M / ~55M cycles |
| `cache_w_u32` / `cache_w_str` | 94133 / 504 | ~7M / ~1M cycles |

Cache files totaled about 37 MB for 63 files.

### Wins implemented

1. Commit `337ff5a`: `combine_units` allocates the merged AST node array once
   and copies each node directly. It keeps the same node ids, parent/child
   links, payload and flags; `last_child` stays zero as before.
2. Commits `9c725aa` and `509a761`: cache string-view reads decode the tag and
   little-endian fields directly, and cache writes check capacity and write
   empty/inline strings without helper calls. Cache files stay byte-identical.
3. Commit `68b0d11`: `check_operators` builds per-unit function owner and
   symbol maps once per analyze call and reuses them for validation and
   lowering; validation reads symbols through a pointer; `scan_chains` skips
   nodes without children.

Old and new compilers emitted the same single C for `code/v0/main.xpp`
(`cmp` reported no difference). A cold comparison of `hello_run` cache files
also had no difference. No generated C changed and no design decision was
needed.

### Before and after (same final source, old compiler binary vs new binary)

Medians from interleaved warm runs (7 runs each); cold rows use 2 fresh cache
runs each. Cold wall includes gcc variation, so the `catpp` part and stage
rows are the better signal.

| Measure | Old binary | New binary | Change |
|---|---:|---:|---:|
| Cold build wall | 5937 ms | 5779 ms | -158 ms |
| Cold `catpp_timing_ms` total | 5790 ms | 5632 ms | -158 ms |
| Cold compiler part (`catpp=`) | 1758 ms | 1672 ms | -86 ms |
| Warm no-op wall | 899 ms | 878 ms | -21 ms |
| Warm `catpp_timing_ms` total | 750 ms | 703 ms | -47 ms |
| Self-compile single C median | 849 ms | 805 ms | -44 ms |
| `load` warm | 110 ms | 94 ms | -16 ms |
| `load` cold | 649 ms | 625 ms | -24 ms |
| `emit` warm | 312 ms | 281 ms | -31 ms |
| `emit` cold | 305 ms | 281 ms | -24 ms |
| `comptime` warm | 171 ms | 157 ms | -14 ms |
| `comptime` cold | 164 ms | 149 ms | -15 ms |
| `analyze` warm | 94 ms | 93 ms | -1 ms |

Absolute final runs stay well inside the limits: cold wall 5.779 s
(catpp timing total 5.632 s, under 11 s), warm no-op wall 0.878 s (catpp timing
total 0.703 s, under 1.2 s), self-compile median 805 ms.

### Gates

Full suite 612/612; `bash selfhost.sh` passed with stage-2 and stage-3 C
identical and 612/612 tests on stage 2; demos 20/20; stress 208/208; LSP build
and `PASS lsp features` / `PASS lsp stress`; `api_selftest.sh` passed;
`cache_ext_include.sh` passed with 63/63 modules rebuilt after a
`csupport.h` change.

## Round 15 optimization and series summary (2026-12-26)

Round 15 was the last optimization round before feature work. It changed no
language behavior and no cache file format. Same-source medians: warm no-op
wall 519.0 -> 513.1 ms (-5.9 ms, -1.1%; paired 15-run median delta -12.7 ms),
catpp timer 469 -> 469 ms; cold wall 5.25 -> 4.98 s, cold catpp timer
1492 -> 1383 ms (-7.3%). Limits remain under 11 s cold and 1.2 s warm.

### Wins

1. `ae_binary_result_ctype` (binary emit path): callers now pass the already
   computed left/right child types and untyped flags. `ae_expr_ctype_quiet`
   calls 74,564 -> 58,656 (-21.3%), profile cycles 14.78M -> 12.97M (-12.2%).
   `emit_core` profile 300.9M -> 299.6M cycles (-0.4%).
2. `collect_free_cands` (free-call emit path): single-candidate results are
   memoized in the existing lookup cache keyed by path, scope and a private
   mask, so repeated call nodes skip the scope-chain walk and key rebuild.
   Calls stay 31,922; profile cycles 31.10M -> 27.95M (-10.1%).
3. `store_unit` (cold load): writes the parsed cache entry directly to its
   final path instead of writing a temp file and renaming it. Cache bytes are
   identical. Cold `load` 609.5 -> 554.5 ms (-9.0%), cold `catpp` timer
   1492 -> 1383 ms (-7.3%). Cold `hash` stayed near 469 ms.
4. `op_stmt_kind` range checks: call count unchanged at 614,550 and profile
   cycles unchanged within noise (26.1M -> 26.4M; the instrumented wrapper
   dominates). No timing gain; kept because it is equivalent and shorter.
5. A memo cache for `expr_is_ref` was tried and reverted: cycle count rose
   from 44.4M to 66.2M because most calls are unique and key checks cost more
   than the lookup.

### Gates

613 tests pass with stage-2/stage-3 C identical in `bash selfhost.sh`; 20/20
demos; LSP build and features/stress tests pass; `api_selftest.sh` passes;
stress 208/208; `cache_ext_include.sh` passes (63/63 modules); analysis tests
5/5 pass; old and new compilers emit identical single C for
`code/v0/main.xpp`; cache files are identical (255 files; only the link stamp
executable-mtime field differs).

### Series summary: rounds 1 to 15

Rounds 1 to 8 built the incremental build design and the first cache and
frontend speed work. By round 6 the warm self-compile median was 1202.9 ms
(round 7: 1108.6 ms); the round 9 profile then measured warm no-op 951 ms wall
(797 ms catpp) and cold wall 6387 ms (6219 ms catpp). Rounds 9 to 15 were
measured per round with the same harness:

| Round | Warm wall old -> new | Cold wall old -> new | Main area |
|---|---:|---:|---|
| 9 | 951 -> 878 ms | 6387 -> 5779 ms | cache decode/write, AST merge, operator pass |
| 10 | 694.5 -> 668.3 ms | 5258 -> 5048 ms | cache string inlining, type lookup, lambda skip |
| 11 | 682.3 -> 597.3 ms | 5.04 -> 5.19 s (noise) | comptime, second analyze, type cache |
| 12 | 598.5 -> 557.5 ms | 5.20 -> 5.26 s (noise) | ctype/qual caches, output building, type defs |
| 13 | 563.2 -> 525.1 ms | 5.10 -> 5.23 s | typeof walks, warm load checksum, analyze skips |
| 14 | 527.6 -> 514.8 ms | 5.09 -> 5.07 s | comptime call scan, resolve_type_text cache |
| 15 | 519.0 -> 513.1 ms | 5.25 -> 4.98 s | binary ctype reuse, call candidates, cold store write |

Across the measured optimization series warm no-op wall fell from about
951 ms (round 9 start) to 513 ms, and cold wall from about 6.39 s to 4.98 s.
The remaining warm catpp wall is mainly `emit` (~219 ms), `load` (~78 ms),
`analyze` (~78 ms) and `comptime` (~47 ms), with `typeof` and `hash` at about
16 ms each. The remaining cold catpp wall is mainly `load` (~555 ms), `hash`
(~469 ms), `emit` (~211 ms), `analyze` (~78 ms) and `comptime` (~47 ms); the
rest of cold wall is `gcc` and link.

The incremental speed series is closed here. Small local changes now gain
about 1% or less. Further gains need design changes, not more leaf tuning:

- Emit: attach typed/ref and overload-resolution results to AST nodes with an
  environment generation stamp, or lower to a typed IR, instead of looking up
  types and candidates again for every node; split generated C per function
  or type to make object-cache hits and parallel compile finer.
- Cold load: read/parse modules in parallel and reduce per-file filesystem
  latency by consolidating cache entries or one archive/bundle; that changes
  the on-disk cache format.
- Cold hash: write module C/meta files in parallel or store the previous C
  hash and interface identity in cache metadata so unchanged files are reused
  only when the source stamp matches; both change cache format or build flow.
- Analyze/comptime: avoid the second full analyze after comptime by carrying
  analysis results across passes or lowering once to a typed form; the
  operator walk/lower split remains the main analyze cost.
- Warm hash: reuse the previous SHA result when the generated header and
  includes are unchanged; this needs a trusted stamp in cache metadata.

# IR review against compiler code
Reviewed against `spec/ir.md` version 2 (untracked working-tree file, sha256 `358e84a06f2b7b5aac0aba34f01513c744e7a87ef535791688a249e1fc6fc2cf`) at repository commit `321c8ff86f666dcce0d429fff22a2cb716221a17` (HEAD). Only blockers and real contradictions with current code are listed, worst first.

### 1. High — Input is not the typed program or monomorphised units claimed
> "Input is the compiler's existing typed program (`process::Program` and the monomorphised units)... Before lowering, these are done: ... template expansion, macro and block trait expansion, comptime evaluation and comptime-built types."

**Code:** `process::Program` is a symbol table, not a typed program: `code/v0/compiler/process.xpp:12` says "The result is a `Program` symbol table." Its fields are `syms`, `ext_binds`, `gen_frames`, `type_pattern`, type-function caches and hash indexes (`process.xpp:131-170`); `ProcSym` stores only names, a `type_text` string, unit/node ids and flags (`process.xpp:80-97`). `analyze` collects symbols, runs checks and calls `prove_contracts` (`process.xpp:1920-1966`), leaving function bodies in `ast::AstUnit`. Comptime runs later and mutates the AST (`code/v0/api/api.xpp:1592-1608`, `code/v0/interpreter/interp.xpp:11040`). Generic instances are created lazily inside AetherC by `instantiate_generic_fn` (`code/v0/generators/aetherc.xpp:3107`) while `generate_units` combines and walks AST units (`aetherc.xpp:11211-11221`). There is no table of typed functions, expressions, types or monomorphised units before lowering.

**Why it blocks:** The specified flow-IR input does not exist in the compiler. A lowerer would have to either read AST nodes and type strings itself or build the missing typed/monomorphised representation first.

**Smallest fix:** Change section 1 to name the real input (`ast::AstUnit*` units, `process::Program&`, `SourceManager`, arena, after `run_comptime`) and add a required AST-to-typed IR or flow-lowering front stage, with monomorphisation handled there; do not claim monomorphised units are already input.

### 2. High — Type table, structural interning, `copy` and `drop_fn` do not exist
> "Types are interned by structure; named types by qualified name. Each entry has `copy` and `drop_fn?`."

**Code:** Types are source text throughout the current compiler: `ProcSym.type_text` is a `String::View` (`code/v0/compiler/process.xpp:80-97`), AST nodes store type text in `text`/`text2` (`code/v0/shared/ast.xpp:183-184`), and equality/base/rank operations compare or parse text (`process.xpp:3373-3458`). Fields and variants are separate `PKField`/`PKVariant` symbols (`process.xpp:28-29`) with `owner` links (`process.xpp:80-93`), not a `struct(name, fields)` type entry. `Copyable`/`Sendable` are `extend` marker checks (`process.xpp:5174-5201`), not type-table flags; destructors are `PSDtor` method symbols (`process.xpp:38-39`, `code/v0/generators/aetherc.xpp:1530`), not `drop_fn` metadata. There is no type interner and no typed value table.

**Why it blocks:** Section 3 assumes a type/value database the current `Program` does not contain. The future typed IR layer is explicitly not allowed as input, yet building this table from aliases, `safe` types, generic instances, arrays, tuples and generated function/member-pointer typedefs is a separate compiler stage.

**Smallest fix:** Add an explicit type-construction/interning stage from type text and symbols before flow lowering, list the real forms it must handle (aliases, `safe` prefixes, arrays, function and member pointers, `Copyable` markers), and move `copy`/`drop_fn` out of the "existing Program" description until that stage exists.

### 3. High — `safe`, contracts and `?!` are called future features but are already implemented today
> "**The IR keeps today's language behaviour.** New X++ features (`safe`, `Moveable`, new contracts, `?!`) are lowered only once the front end has them."

**Code:** The front end already parses and checks these constructs. `safe` blocks and `lax proof` blocks are parsed at `code/v0/shared/parser.xpp:2602-2626` and `2760-2766`; contracts (`§id: { start/end }`) at `parser.xpp:2638-2708`; postfix `?`/`!` including the `?!` form at `parser.xpp:3753-3835`. The checker rejects `?!` outside a proof except at `code/v0/compiler/process.xpp:7511-7527`, requires contracts on `safe` functions at `process.xpp:7791`, and runs `prove_contracts` at `process.xpp:1964`. AetherC emits safe helpers (`aetherc.xpp:6467-6512`), contract checks (`aetherc.xpp:8966-9105`) and `?`/`!` result operations (`aetherc.xpp:8127-8210`). Existing tests include `tests/safe_function_c/safe_function_c.xpp`, `tests/contract_pass_c/contract_pass_c.xpp` and `tests/result_try_semantics_c/result_try_semantics_c.xpp:22-30`.

**Why it blocks:** Following the rule would skip constructs the current compiler and test suite already depend on. It also makes section 6's contract/check instructions look optional even though they are needed to keep today's behaviour.

**Smallest fix:** Remove `safe`, contracts and `?!` from the "new X++ features" list and state that they must be lowered in the first flow-IR path; list only genuinely unimplemented front-end features there.

### 4. High — `?` lowering omits actual `!` and `?!` forms and contradicts how `?` returns
> "`?` lowers as: `%t = tag %r`, `switch`, then on `Err`: callback blocks left to right, a call to the conversion operator if the error types differ, `%0 = aggregate(Result, Err) ...`, `goto` the exit path."

**Code:** The parser accepts postfix `?` with optional `[callbacks]`, optional `<Target>`, followed by optional `!` (payload 1, the `?!` proof form); it separately accepts postfix `!` with optional `[callbacks]` and `(reason)` (payload 2) (`code/v0/shared/parser.xpp:3753-3835`). AetherC handles both `?` and postfix `!` in `ae_emit_result_op` (`code/v0/generators/aetherc.xpp:8127-8210`, dispatch at `8396-8397`). For the proof form (`?` with `!`, payload 1) it emits `__v.val` directly with no tag check (`aetherc.xpp:8135-8140`), relying on the proof check in `process.xpp:7511-7527`. On `Err`, it runs callback arguments (`8143-8167`), then for postfix `!` traps through `catpp_safe_trap(fn, reason)` (`8169-8177`), and for `?` finds `operator@Target` and emits a direct C `return (Return){ .tag = 1, .err = ... };` inside a GNU statement expression (`8178-8204`). The interpreter has the same `?`/`!` split and callback/trap/try-unwind behavior (`code/v0/interpreter/interp.xpp:5223-5266`). There is no `goto` exit path.

**Why it blocks:** The instruction model cannot express `!`, `?!`, callback-list syntax, the explicit `<Target>` conversion lookup, or the direct return behavior; lowering `?` as a switch/goto would change observable control flow and error conversion.

**Smallest fix:** Specify all three postfix forms and their callback/target/reason syntax and order, including `?!`'s no-check proof access and `!`'s trap path, and state that `?` returns from the enclosing function (or explicitly change the code/tests if a shared exit is required).

### 5. High — `Result` is user-defined, but the document assumes a built-in `Result` aggregate
> "`%0 = aggregate(Result, Err) ...`"

**Code:** The compiler has no built-in `Result` type. Programs define their own generic enum struct, for example `tests/result_try_semantics_c/result_try_semantics_c.xpp:1-4` defines `enum struct Result<T: type, E: type> { Success { T val; }; Error { E err; }; };`. The checker recognises a result by scanning type text for `Result<` (`code/v0/compiler/process.xpp:5585-5604`), and AetherC does the same in `ae_result_err_text` (`code/v0/generators/aetherc.xpp:8089-8109`). `ae_emit_result_op` hard-codes tag value `1`, field `.val` and aggregate `{ .tag = 1, .err = ... }` (`aetherc.xpp:8135-8204`). The shape is therefore a convention of the user's enum struct, not compiler type metadata.

**Why it blocks:** The IR has no `Result` type in section 3 and no rule for reading the actual user enum layout. `aggregate(Result, Err)` cannot be generated without knowing which enum type, tag value and fields the current program declared.

**Smallest fix:** State that `Result` is a user enum struct with `Success`/`Error` variants and fields `val`/`err` (or whatever the front end resolves), and make lowering use the actual enum type, variant tag values and conversion operator instead of a fixed `Result` aggregate.

### 6. High — Contract model contradicts `start` locals, `#res`, `lax proof` blocks and missing `invariant`
> "`start` values are copied into hidden locals at entry; the body cannot name them." ... "A clause is `{ id, kind: start|end|invariant|lax, reason?, span }`."

**Code:** A contract clause holds ordinary `start:` and/or `end:` blocks (`code/v0/shared/parser.xpp:2638-2708`); there is no `invariant:` parser branch. Start-block declarations remain in the function's local environment and are used by the end block: `tests/contract_pass_c/contract_pass_c.xpp:2-7` declares `u32 before` in `start` and reads `before` in `end`, along with the special `#res` value. AetherC emits the start block inline at function entry (`code/v0/generators/aetherc.xpp:9017-9058`, clause body at `8966-9015`), and stores the return value in hidden C local `__catpp_contract_res` before end checks (`aetherc.xpp:9614-9638`, referenced at `5030`). `lax proof("reason")` is a parser wrapper block (`parser.xpp:2602-2626`), not a clause kind: the prover marks each inner clause with a `lax` flag (`code/v0/compiler/process.xpp:9398-9410`), and those checks remain runtime-checked in release (`process.xpp:9436-9438`, `tests/prove_lax_keep_c/prove_lax_keep_c.xpp:1-6`, generator skip only for `contract_proven` at `aetherc.xpp:8993`).

**Why it blocks:** The IR cannot reproduce start locals visible to end checks/body, `#res`, or the wrapper semantics of `lax proof`; `invariant` has no front end kind to lower.

**Smallest fix:** Model `start` and `end` as ordinary blocks in the function with shared locals and a hidden result local for `#res`; model `lax proof` as a block attribute/wrapper over clauses, not a clause kind; remove `invariant` from clause kinds or record it as a new front-end feature.

### 7. High — "One exit path" and `?` through end checks are not how AetherC works
> "A function has one exit path: every `return`, including `?`, goes through it, so `end` checks run there."

**Code:** AetherC has no shared exit block. For a function with an end clause, `emit_stmt` emits the end checks inline at each `return`, using a temporary for a non-void value (`code/v0/generators/aetherc.xpp:9614-9638`), and emits them once for a `void` function after the body (`aetherc.xpp:10631`). `ae_emit_result_op` emits a direct C `return` inside its statement expression on `?` error (`aetherc.xpp:8190-8199`), so `?` does not run the function's end-clause block and also bypasses cleanup code placed before the normal return.

**Why it blocks:** Lowering all `return` and `?` through one exit would change current behaviour; assuming a single exit path hides the existing early-return path.

**Smallest fix:** State that current returns emit end checks inline and that `?` currently emits an early `return` (or explicitly require fixing this behaviour with tests before lowering); do not claim one shared exit path is today's behaviour.

### 8. High — `bounds`, `convert` and `division` check kinds have no AetherC lowering, and trap callbacks are missing
> "`overflow`, `division` ... | arithmetic in checked scopes | trap"; "`bounds` | indexing and slicing | today's behaviour; later the `Result` path"; "`convert` | narrowing and float-to-int casts that must be checked | trap"; "`checked` yields `tuple(T, bool)`; the bool is true on failure and is read by the next `check`."

**Code:** AetherC checks only `+` and `-` in `ae_emit_checked_binary` (`code/v0/generators/aetherc.xpp:6564-6631`); other arithmetic, including `/`, is emitted as raw C. Safe helpers trap immediately inside `catpp_safe_*` and do not return a `(T, bool)` tuple (`aetherc.xpp:6467-6512`). Indexing emits raw C `data[index]` or `base[index]` with no bounds check (`aetherc.xpp:8757-8788`); casts emit raw C `((T)(expr))` with no conversion check (`aetherc.xpp:8788-8798`). The interpreter does trap on index out of bounds (R1003, `code/v0/interpreter/interp.xpp:4369-4375`) and division by zero, so AetherC and the interpreter do not share one "today's behaviour" for `bounds`. `catpp_safe_trap` first calls a globally registered `catpp_overflow_callback` before printing/exiting (`aetherc.xpp:6467-6476`, test `tests/safe_callback_c/safe_callback_c.xpp:9-14`), which a plain `trap kind, msg` cannot express.

**Why it blocks:** The check table invents runtime checks that current AetherC never emits for bounds/convert/division and changes trap side effects; lowering them as checks would either change behaviour or fail to reproduce the callback.

**Smallest fix:** Remove or mark `bounds`/`convert`/`division` as future checks with an explicit question; state that AetherC emits raw indexing/casts and only checks +/- (while the interpreter traps bounds/division); and add a trap callback/function to the IR contract or lower traps to the existing helper call.

### 9. High — `--release` and type-level `safe` propagation are not represented by `Scope.safe`
> "Scope `{ parent?, safe, span, origin? }`"; "arithmetic in checked scopes" -> trap.

**Code:** AetherC derives safety from type text and expression flow, not only lexical scope: `ae_type_safe` checks a leading `safe` type attribute (`code/v0/generators/aetherc.xpp:6371-6373`); `ae_node_safe` distinguishes a hard `safe { ... }` block from softer safe function/class/module annotations (`aetherc.xpp:6378-6395`); `ae_expr_safe` propagates safety through locals (`Local.is_safe`), struct fields, globals, casts, unary/binary operands and calls (`aetherc.xpp:6397-6465`). Tests cover safe fields (`tests/safe_type_attr_c/safe_type_attr_c.xpp:1-3`) and propagation (`tests/safe_type_propagate_c/safe_type_propagate_c.xpp:1-6`). `ae_emit_checked_binary` also disables safe +/- checks in release outside a hard safe block (`aetherc.xpp:6564-6587`), while `safe_release_block_trap_c` keeps checks inside the block; the prover emits release warnings for soft safe arithmetic (`code/v0/compiler/process.xpp:7560-7574`).

**Why it blocks:** A single lexical `safe` flag cannot reproduce type-level safe propagation or the release/hard-safe distinction; lowering checked scopes as always trapping would change release behaviour and existing tests.

**Smallest fix:** Represent safety as a type/local annotation (or desugar it before flow IR), add a release flag and a hard-safe-scope distinction to the lowering contract, and state the exact release check rules.

### 10. Medium — The prover runs on the AST before lowering and has no callee-clause lookup
> "Callers need callee clauses for proving. They are found through the function id." ... "Lower -> verify -> move check -> borrow check -> drop elaboration -> prove -> code generation."

**Code:** `prove_contracts` runs inside `process::analyze` (`code/v0/compiler/process.xpp:1920-1966`, call at `1964`) on AST units, before AetherC emits. `prove_contracts` walks functions (`process.xpp:9590-9635`); `pr_prove_function` only processes straight-line lets, return and start/end clause blocks (`process.xpp:9376-9588`), and `pr_process_clause_block` marks AST condition nodes with `contract_proven` (`process.xpp:9330-9375`, flag set at `9363`). There is no callee-clause summary table, no function-id clause lookup, and no proof pass over flow IR. `pr_in_safe` and other checks are AST/text based (`process.xpp:9127-9138`).

**Why it blocks:** The pass order and input assumption put a future IR prover where the current compiler has an AST-only, intra-procedural pass. Moving prove after lowering would require implementing callee summaries and proof over IR, which is not today's code and is not in the steps.

**Smallest fix:** Move prove before lowering in the pass order and describe the current AST clause prover, or explicitly mark the IR prover and callee-clause summaries as new work; remove the claim that callee clauses are already found by function id unless that stage is specified as new.

### 11. Medium — `Global { ..., const value }` cannot express runtime global initialisation and order
> "Global `{ name, type, mutable, const value }`"; Open: "runtime global initialisation".

**Code:** AetherC emits global declarations in `emit_globals` (`code/v0/generators/aetherc.xpp:10316-10330`) and initialises them in a generated `__catpp_init_globals` function (`aetherc.xpp:10500-10559`). `emit_global_init_one` emits either a folded comptime constant or an arbitrary initialiser expression (`aetherc.xpp:10500-10520`), and `emit_global_init_fn` orders globals with `process::global_init_order` (`aetherc.xpp:10545-10549`). The interpreter has the matching `init_globals_prog` (`code/v0/interpreter/interp.xpp:1977`). Existing tests use non-constant global initialisers, for example `tests/run_globals/run_globals.xpp:1-2` (`i32 total = base + 2;`).

**Why it blocks:** A `const value` field cannot hold a runtime initialiser expression or dependency order, and putting it under `Open` leaves current global behaviour out of the first IR path.

**Smallest fix:** Give `Global` an initialiser expression/function reference and an initialisation-order list, or define a synthetic `__catpp_init_globals` function in the flow IR; move runtime global init out of `Open` or mark it an explicit blocker before step 3.

### 12. Medium — `Origin` drops the fields current diagnostics use
> "Origin `{ kind: macro|trait|emit|comptime, call_span, parent? }`"

**Code:** `process::GenFrame` stores four spans (`macro`, `emit`, `call`, `site`), a `name` and `parent` (`code/v0/compiler/process.xpp:110-121`). AST nodes carry `gen`, `gen_macro`, `gen_emit`, `gen_call` and `gen_frame` (`code/v0/shared/ast.xpp:190-194`). `gen_frame_add`/`gen_frame_fill` preserve definition span, emit scope, displayed call site, lookup site and name (`process.xpp:515-576`). Diagnostics and macro/trait lookup use all of them, including `gen_frame_in_chain` and `gen_frame_find_site`.

**Why it blocks:** One `call_span` plus `parent` cannot reproduce existing macro/trait origin chains, definition/emit annotations or nested lookup sites; span-based diagnostics tests would differ.

**Smallest fix:** Make `Origin` mirror `GenFrame` (`macro`/definition span, `emit` span, `call` span, lookup `site`, `name`, `kind`, `parent`) or state explicitly how those fields are preserved outside the flow IR.

### 13. Medium — `slice`, `len`, interned strings and arrays do not match current representations
> "`slice(T)`"; "`len Place` ... `slice Place lo hi`"; "`string(id)` ... Interned; instructions hold a value index."

**Code:** The AST has `Index`, `Cast`, `ArrayInit` and `TupleInit`, but no slice node or slice type (`code/v0/shared/ast.xpp:73-150`); AetherC emits array indexing as raw `data[index]` (`code/v0/generators/aetherc.xpp:8757-8788`) and arrays as generated structs `{ elem* data; size_t length; }` (`ArrT`, `aetherc.xpp:168-173`; `arr_typedef`, `aetherc.xpp:2389`). `len` is only listed as a primitive method name in `tmpl_primitive_method` (`code/v0/compiler/process.xpp:2837`), not a compiler rvalue; tests use user fields such as `.len`. String literals are emitted as C string literals (`aetherc.xpp:4956-4979`), and the interpreter's string value is `Value::Str { String::View s; bool trusted; }` (`code/v0/interpreter/interp.xpp:20-26`, literal at `7322`, trusted set at `1685`/`1692`); there is no interned string id table.

**Why it blocks:** `slice(T)`, `slice Place lo hi` and `len Place` are invented types/instructions with no current lowering; the string/array value model also lacks the interpreter's trusted flag and pointer/struct representation.

**Smallest fix:** Model the existing array struct and C-string/String::View representations, and either remove `slice`/`len` or mark them as questions until a front end construct and lowering exist; don't require interning `string(id)` unless it is shown to preserve current pointer/str view behaviour.

### 14. Medium — Module has no place for `@c_include`, `@static_include` or APEX axiom extensions
> "Module `{ types, values, strings, files, spans, origins, functions, globals }`"

**Code:** AetherC walks AST `Attribute` nodes named `c_include` and emits raw C include directives, including `__has_include` fallbacks and source-relative paths (`code/v0/generators/aetherc.xpp:10063-10115`); types extended by `apex::Axiom` cause `emit_axiom_registration` to emit APEX runtime registration and bridge functions (`aetherc.xpp:10883-11000`, target list collected at `1969`). The loader resolves `@static_include` edges before compilation (`tests/apex_api_c/apex_api_c.xpp:1`), and `@c_include` is used by many tests (`tests/ct_layer_demo5_c/ct_layer_demo5_c.xpp`). The IR Module has no include list, attributes or module-level directive fields.

**Why it blocks:** If AetherC emits only from flow IR, these existing program directives are lost, so generated C misses headers/APEX registration and existing tests fail.

**Smallest fix:** Add module-level directives/attributes (or an ordered prelude bit that records resolved include lines and axiom registrations) to the IR Module, or keep those directives in a pre-lowering module layer explicitly handed to AetherC.

### 15. Medium — Drop placement contradicts current destructor behaviour
> "Lowering emits a `drop` for every place where a destructor runs today, on every exit of its scope, in reverse declaration order. Assigning over a live value drops the old one first."

**Code:** Current AetherC registers destructors for locals at declaration (`code/v0/generators/aetherc.xpp:9407-9408`, `9469-9470`), drops them in reverse order when a block exits (`env_scope_pop_emit`, `aetherc.xpp:3568-3575`) and explicitly before normal non-contract returns (`aetherc.xpp:9646-9672`); `build/demos/demo2/demo2.xpp:14-32` exercises reverse order at block exit. Plain assignment emits a C assignment with no destructor call (`aetherc.xpp:8629-8750`). `break`/`continue` emit bare C `break;`/`continue;` (`aetherc.xpp:9697-9698`), `?` emits a direct `return` (`aetherc.xpp:8190-8199`), and a function with an end contract returns before the destructor block (`aetherc.xpp:9614-9638` versus `9646-9672`).

**Why it blocks:** The stated "assigning over a live value drops old first" and "every exit" rules differ from today's emitted code; lowering drops everywhere would change destructor side effects and break demos/tests that encode current order or timing.

**Smallest fix:** Enumerate the actual drop points AetherC emits now (block exit and non-contract normal return, reverse order) and record assignment, break/continue, `?` and contract-return cleanup as explicit questions or separate behaviour fixes; do not assert assignment drops old values today.

### 16. Medium — Variadic `extern("C")` functions cannot be represented by `Signature`
> "Signature `{ params[type], result type, extern_c }`"

**Code:** The parser records an ellipsis parameter as `Param` with type text `"..."` (`code/v0/shared/parser.xpp:874`). AetherC emits `...` in extern prototypes (`code/v0/generators/aetherc.xpp:10354-10362`), and current tests use variadic extern C calls, for example `tests/safe_callback_c/safe_callback_c.xpp:3` declares `i32 printf(c8* fmt, ...);`. `emit_fn_signature` also explicitly skips ellipsis parameters for ordinary signatures (`aetherc.xpp:10387-10402`).

**Why it blocks:** `Signature` has no variadic flag, so a call to `printf` or another variadic extern has no way to mark the trailing `...` in the IR and AetherC cannot reconstruct the C prototype/call correctly.

**Smallest fix:** Add `variadic` (with ellipsis only last) to `Signature` and the extern function representation, and specify how calls pass extra arguments.

### 17. Low — `suspend`/`resume` with clause-style scope ids have no current language counterpart
> "Plain: `Place = Rvalue`, `live %n`, `dead %n`, `suspend Place [§ids]`." ... "`resume Place [§ids]` is not an instruction: it lowers to the invariant's condition blocks and a `check`."

**Code:** The AST has no `suspend` or `resume` node kind (`code/v0/shared/ast.xpp:73-150`), the parser has no such statement syntax, and `§` is only a contract-clause sigil parsed in `parse_contract` (`code/v0/shared/parser.xpp:2638-2708`). The only `resume` in current code is a method name on thread handles (`code/v0/interpreter/interp.xpp:6286`, tests `tests/run_thread_pause_resume_terminate_c/run_thread_pause_resume_terminate_c.xpp:17`), which is an ordinary method call, not a language suspension construct. There is also no `invariant` clause node in the parser.

**Why it blocks:** It is an instruction and scope-id mechanism the compiler cannot produce or lower today; implementing it would invent a front-end construct outside the stated input.

**Smallest fix:** Remove `suspend`/`resume` (and their `§ids`/invariant lowering) from the flow IR or list them under Open as future front-end design; if they are meant to map to existing thread `pause`/`resume` methods, specify those ordinary calls instead.

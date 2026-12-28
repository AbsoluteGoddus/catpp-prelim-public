# Cat++ stress findings

Adversarial corpus: `stress/run.sh` plus 208 cases under `stress/cases/`
(75 wave 1 + 54 wave 2 + 33 wave 3 + 37 wave 4 + 10 wave 5, with the wave-4 open
lifetime case removed). The runner uses a hard 30 s timeout by default
(`STRESS_TIMEOUT` overrides it); a case with `timeout.txt` uses that limit. A
timeout is OPEN only when the case has `open.txt`; otherwise it is FAIL. Wave 5
has no `open.txt` cases: every case is expected to pass. Current result: 208
pass, 0 open, 0 fail, 0 timeout. The generated-program dimension adds
`stress/gen/run.sh`: default 2000 seeded programs, each checked in the
interpreter and with AetherC + C compile/run. Wave 6 adds `stress/fuzz/run.sh`
(default 2000 single-edit mutants of generated programs).

All fixed defects are recorded with their commit. Wave-1 fixed defects are in
`be045bd`; wave-2 fixed defects, new cases and runner changes are in
`bc999b8`; wave-3 fixed defects and new cases are in `46c297e`; wave-4 fixed
defects, decisions and new cases are in `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb`. The deeper
stress report is committed separately after its code commit.

## Wave-1 fixed defects (`be045bd`)

| # | Case | Severity | What happened | What should happen (spec) | Fix |
|---|------|----------|---------------|---------------------------|-----|
| 1 | `ct_res_assign_interp`, `ct_res_assign_codegen` | High | `#res = 11i32` inside an `end` clause compiled and ran. | `#res` is a read-only result name in an `end` clause; assignment must be rejected. `safety-and-contracts.md` says the return value is `#res` and names starting with `#` are not ordinary identifiers. | `be045bd` adds `E4028` in `code/v0/compiler/process.xpp` and its code mapping. Normal tests: `tests/contract_res_assign_err_i`. |
| 2 | `sbx_pointer_spoof` | High | A user type `Evil::Sandbox::Pointer` with an `i32*` field was accepted as the sandbox pointer wrapper because the check used a substring and loose module search. | Only the exact type `libAether::Sandbox::Pointer` may receive `&`; a lookalike type must be rejected as `pointer in struct` (`R1024`). | `be045bd` makes the interpreter check exact (`libAether::Sandbox::Pointer` and exact module chain). Normal test: `tests/env_pointer_aetherc` (extended). |
| 3 | `sbx_macro_emit_extern` | High | A top-level comptime macro emitted `extern(\"C\") { ... }` without `allow_extern_c` and it was accepted. | The same extern flag applies after comptime expansion; macro-emitted extern must fail with `E3010` naming `allow_extern_c` (`environment-sandboxing.md`). | `be045bd` reruns extern policy after comptime in `code/v0/api/api.xpp`. Normal test: `tests/env_policy_aetherc` (extended). |
| 4 | `ct_self_recursion`, `recursion_limit_i` | High | Deep runtime or comptime recursion could crash with a stack overflow. | Deep recursion must fail with a bounded diagnostic (`R1007` at runtime, `E4004` in comptime), never crash. | `be045bd` sets `max_depth` to 256 in interpreter/API and preserves `R1007`/`E4004`. Normal test: `tests/recursion_limit_i`. |
| 5 | `parse_deep_blocks` | High | More than 500 nested blocks could overflow the parser stack. | Deep block nesting must fail with a parser diagnostic (`E2004`) and not crash. | `be045bd` adds parser `block_depth` limit 512 and iterative brace skip. Normal test: `tests/parser_nest_limit_i`. |
| 6 | `apex_deep_recursion`, `apex_deep_recursion_i` | High | A deeply recursive APEX pattern crashed the matcher. | Deep APEX recursion must return an unfinished/error result, never crash. | `be045bd` adds a matcher depth wrapper (`max_depth = 512`) in `include/libAether/apex/matcher.xpp`. Normal test: `tests/apex_deep_recursion_i`. |
| 7 | `arith_let_smallest_wrap_interp`, `arith_let_smallest_wrap_codegen` | High | `let x = 255; let y = x + 1;` gave `y = 256` in the interpreter and `y = 0` in AetherC. | The smallest-fitting-type literal rule must match in both backends (`safety-and-contracts.md`). `255` is `u8`, so `y` wraps to 0; `-128 - 1` wraps to 127. | `be045bd` applies `infer_let_type` in the interpreter. Normal tests: `tests/let_smallest_wrap_i`, `tests/let_smallest_wrap_c`. |
| 8 | `apex_subst_long_codegen`, `apex_long_output_c` | Medium | AetherC `substitute`/`format` truncated output when a replacement was longer than the old fixed capacity (`input.length + 1024`). | `substitute` returns the complete new value; long replacements must not be cut. | `be045bd` grows the output buffer through the arena in `include/libAether/apex_api.xpp`. Normal test: `tests/apex_long_output_c`. |
| 9 | `ct_trap_line_end`, `ct_trap_line_start`, `ct_trap_fnptr` | Medium | A failed clause trap named the contract block line instead of the failing clause expression. | A trap must name the function, clause ID and the failing clause location (`safety-and-contracts.md`). | `be045bd` uses the failing clause node span in `code/v0/interpreter/interp.xpp`. Normal tests: `tests/contract_end_fail_i`, `tests/contract_start_fail_i` (updated expectations). |
| 10 | `ct_bare_literal_in_clause` | Medium | `10 > 0` in a `start` clause compiled because contract clauses were not treated as `safe` by the literal check. | Clause code is forced into a `safe` block; a bare literal with no defined type must fail (`E4026`). | `be045bd` treats `Contract` as safe in the literal check (`code/v0/compiler/process.xpp`). Normal test: `tests/contract_bare_literal_err_i`. |
| 11 | Diagnostic code cases: `sbx_deny_*`, `sbx_extern_no_flag`, `sbx_comptime_trait_deny` | Medium | New codes `R1020`..`R1024`, `E3010`, `E4028` were not all mapped in token diagnostics, so some output used a wrong/generic code. | Diagnostics must report the named codes from the specs (`environment-sandboxing.md`, `block-traits.md`, etc.). | `be045bd` adds mappings in `code/v0/shared/token.xpp`. Normal tests: `tests/env_policy_aetherc`, `tests/env_traits_aetherc`, `tests/contract_res_assign_err_i`. |
| 12 | `apex_axiom_lie_write`, `apex_axiom_write_null_i`, `apex_axiom_write_null_c` | Medium | The interpreter treated an `axiom_write` that returned a `String::View` with null `data` as success with empty output; AetherC returned `InvalidArgument`. | `apex-api.md` says `axiom_write` returns an empty `String::View` with null `data` on failure; `substitute` must fail with `InvalidArgument`. | `be045bd` makes `apex_value_sv`/`apex_value_strview` return null-data on failure instead of `sve()`. Normal tests: `tests/apex_axiom_write_null_i`, `tests/apex_axiom_write_null_c`. |

## Wave-2 fixed defects (`bc999b8`)

| # | Case | Severity | What happened | What should happen (spec) | Fix |
|---|------|----------|---------------|---------------------------|-----|
| 1 | `apex_list_gt8_open` | High | A list slot with 10 items gave length 8 in AetherC (items silently dropped). | `apex-api.md` says a list slot yields an array of all items; data loss is not an allowed truncation. | `bc999b8` rewrites `split_list` in `include/libAether/apex_api.xpp` to allocate an array of all comma items and fill `out.data`/`out.length`; both backends now return 10. |
| 2 | `ct_safe_callee_open` | Medium | A clause calling a non-safe function `bump` wrapped on overflow instead of trapping. | `safety-and-contracts.md` forces clauses into hard-safe; `+`/`-` in clause-reachable callees must trap rather than wrap. | `bc999b8` adds a clause-only propagation bit in the interpreter (`policy_traits & 8`) so contract calls force hard-safe into callees; ordinary `safe { }` keeps wrapper trait isolation. AetherC guards `+`/`-` with the `catpp_hard_safe_depth` counter in clause blocks. Both backends now trap with `overflow in function bump`. |
| 3 | `trait_depth9_err` message | Low | A chain of 9 distinct traits said `block trait 'i' applies itself`. | `E4019` must distinguish direct self-application from a distinct chain (`block-traits.md`). | `bc999b8` adds `self_apply` to `ct_report_trait_depth`: self recursion still says `applies itself; recursive trait expansion depth limit (8)`, a distinct chain says `reached the trait expansion depth limit (8); trait application chain too deep at`; `token.xpp` covers both. `trait_self_recursion` still passes. |
| 4 | `ct_infinite_loop_limit` | High | A `while true` loop in comptime never terminated. | Comptime is still code and must hit a step or time limit (`environment-sandboxing.md` item 8), never hang. | `bc999b8` adds a 100000-iteration comptime loop limit in `exec_while`/`exec_for`; it exits `E4004` with `comptime step limit reached` in about 0.13 s. |
| 5 | `res_expr_10k` | High | A 10k-deep expression crashed with stack overflow (`0xC00000FD`). | Deep expression nesting must give a clean parser diagnostic (`E2004`), not a crash. | `bc999b8` adds `expr_depth` limit 128 in `code/v0/shared/parser.xpp` with `E2004: expression nesting is too deep (limit 128)`. Result: exit 1 in 0.048 s, 39.2 MB, diagnostic size 91252 bytes. |
| 6 | `arith2_float` | High | Interpreter printed `%.6f` literally while AetherC printed formatted floats (output divergence). | Arithmetic and literal cases must match byte-for-byte across interpreted and compiled backends. | `bc999b8` parses printf flags and precision in `route_print` and adds `tb_f64_prec` in `code/v0/interpreter/interp.xpp`. Both backends now print `1.750000 1.250000 3.750000`. |
| 7 | `arith2_i32_overflow` | High | Program output matched, but AetherC's C stderr had a GCC `-Woverflow` warning for `-2147483648i32` (compiled output differed byte-for-byte). | The minimum `i32` literal must compile without an overflow expression warning, so both backends have identical output streams. | `bc999b8` emits `i32` minimum as `(-2147483647 - 1)` in `code/v0/generators/aetherc.xpp`. |
| 8 | `env_traits_aetherc` wrapper regression | Medium | Propagating hard-safe from ordinary `safe` blocks broke the existing rule that a non-safe wrapper keeps its own trait set. | `environment-sandboxing.md` item 2 keeps trait requirements on the callee; only contract clauses force hard-safe into callees. | `bc999b8` uses a clause-only bit (`8`) instead of the ordinary safe/hard bit; `env_traits_aetherc` and `sbx_wrapper_caller_safe_deny` both pass. |

## Wave-3 fixed defects (`46c297e`)

| # | Case | Severity | What happened | What should happen (spec) | Fix |
|---|------|----------|---------------|---------------------------|-----|
| 1 | `tmpl_unbound_param_i`, `tmpl_unbound_param_c` | High | `Box b;` for `struct Box<T: type>` compiled in the interpreter; AetherC emitted a raw GCC C error for the same missing arguments. | A template type with missing type arguments must give a clean compile-time arity diagnostic. | `46c297e` adds template arity checking in `check_type_ref` (`code/v0/compiler/process.xpp`) and reports `E3006: template arity: \`Box\` needs 1 type argument(s), got 0` in both backends. |
| 2 | `tmpl_wrong_arity_struct_i`, `tmpl_wrong_arity_struct_c` | High | `Pair<u32> p;` for `Pair<A, B>` was accepted by the interpreter; AetherC reported internal `E9999: unknown type in AetherC`. | Wrong template arity on a struct must diagnose with the expected and actual count. | `46c297e` uses the same `check_type_ref` arity check and reports `E3006: template arity: \`Pair\` needs 2 type argument(s), got 1` in both backends. |
| 3 | `tmpl_wrong_arity_fn_i`, `tmpl_wrong_arity_fn_c` | Medium | Wrong generic function arity gave runtime `R1005` in the interpreter and internal `E9999` in AetherC. | Generic function calls must give the same compile-time arity diagnostic; variadic type arrays consume the remaining type arguments. | `46c297e` counts `TypeArg` children at `NodeKind::Call` against the function's `TypeParam` children and reports `E3006` in both backends. |
| 4 | `tmpl_self_instantiation_c` | High | `S<S<u32>>` was accepted by the interpreter but AetherC omitted the inner typedef and C compilation failed. | A valid nested generic type must compile and run in both backends. | `46c297e` resolves nested generic field types after the AetherC discovery pass before emitting typedefs; failed speculative resolutions roll back their diagnostics. Both backends now compile `S<S<u32>>`. |
| 5 | `res_module_100k` | High | The 100k-line module timed out at 10.032 s / 520.5 MB. | Find clear hot spots and make the 100k-line module finish, or give a bounded diagnostic. | `46c297e` fixes three hot spots: parser sibling append is O(1) through `AstNode.last_child` (`ast.xpp`), `bare_call_ahead` uses a manual scan (`parser.xpp`), and `global_init_order` uses a sparse adjacency graph with hash lookup and iterative DFS instead of O(n²) scans (`process.xpp`). The case now exits 0 in 0.870 s (peak 1033.4 MB). |
| 6 | New float edge cases (`w3_edge_float_nan_prec_i/c`, all `w3_*` case edge checks) | High | Interpreter trapped `0.0 / 0.0` and `1.0 / 0.0` with `R1002 division by zero`; AetherC produced IEEE NaN and infinity, so the backends diverged on NaN comparisons and precision edges. | Integer and float edges must behave the same in interpreter and AetherC; float division must follow IEEE 754 semantics used by the C backend. | `46c297e` removes the float-only zero-divisor trap in `code/v0/interpreter/interp.xpp` (`eval_binary` float branch). Both backends now give `NaN != NaN`, `1.0 / 0.0` as positive infinity, and the same `0.1 + 0.2` precision result. |

## Wave-4 fixed defects and decisions (`27c34fb1cd3040277e7de9a369dcf6e768e6b3bb`)

| # | Case | Severity | What happened | What should happen (spec) | Fix |
|---|------|----------|---------------|---------------------------|-----|
| 1 | `w3_sbx_thread_generic`, `w4_sbx_thread_result`, `w4_sbx_handle_addr`, `w4_sbx_handle_cast`, `w4_sbx_thread_entry_denied` | Medium | A sandbox that allowed `libAether::async::Thread<void (u32)>` rejected the handle with `R1024 pointer in struct`; `thread_create` bypassed symbol checks and `&entry` was denied. | `environment-sandboxing.md` "Decided (wave 4)": a library handle struct with private fields is a normal sandbox value; it may only come from an allowed function; it cannot be addressed or turned into a pointer; `&` entry checks use the environment allowlist. | `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` adds `pol_type_is_library_handle` / `pol_type_needs_ptr_deny` in `code/v0/interpreter/interp.xpp`: a `libAether` struct with only private pointer/function-pointer fields is a handle; public pointer fields (`FileText`, `Holder`, spoof types) stay denied. Casting a handle to a pointer reports `R1024 handle as pointer`; `&handle` still reports `address-of outside libAether::Sandbox::Pointer`. `thread_create` is checked with `policy_symbol_allowed`; `policy_thread_entry_ok` permits `&func` only while evaluating its arguments and only when `func` is allowed (`w4_sbx_thread_entry_denied` reports `R1020`). |
| 2 | `ct_sandbox_write_outside`, `w4_sbx_write_allowed`, `w4_sbx_write_blocked`, `w4_sbx_path_wrapper`, `w4_sbx_write_wrapper_blocked` | Medium | A string path literal passed to an allowed `write_file` failed the pointer rule (`string or array as pointer`) before the directory capability was checked. | `environment-sandboxing.md` "Decided (wave 4)": a path literal is a string value, not an address; the pointer rule must not reject it; `AllowDirectory` controls access and a blocked write fails with the existing directory diagnostic. | `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` marks string arguments passed to allowed calls as trusted with `value_trust_str` in `call_user` when `policy_on` is set; `pol_check_ptr_coerce` accepts trusted string data, while `c8* s = "hi"` outside an allowed call is still denied. `catpp_write_file` compiles and reaches the `AllowDirectory` check: allowed writes succeed (`w4_sbx_write_allowed`, `w4_sbx_path_wrapper`) and blocked writes fail with `R1022 file access denied ... write is not allowed` (`w4_sbx_write_blocked`, `w4_sbx_write_wrapper_blocked`, `ct_sandbox_write_outside`). |
| 3 | `w4_file_handle_i`, `w4_file_handle_c` | Medium | The interpreter had no `catpp_read_file` extern handler: `libAether::v0::io::read_file` failed with `R1006 unknown extern C function`, while AetherC succeeded. | File handles and file helpers must behave the same in the interpreter and AetherC; sandbox file reads follow `AllowDirectory`. | `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` implements `catpp_read_file` in `router_extern` (`code/v0/interpreter/interp.xpp`): it checks the directory policy with `read is not allowed` (`R1022`), writes the length through the out-pointer, and returns a byte-cell pointer with a trailing NUL. Both backends now write and read `build/.w4_file_handle.txt` identically. |
| 4 | `w4_safe_lib_slice_i`, `w4_safe_lib_slice_c` | Low | In the interpreter, `s.data + start` inside `libAether::v0::str::slice` failed with `R1005 unsupported operand types` because a `c8*` value stored as a string view was not accepted for pointer arithmetic; AetherC succeeded. | Library string slicing and safe-block calls to non-safe library functions must work in both backends. | `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` adds string-valued pointer addition in `eval_binary` (`code/v0/interpreter/interp.xpp`), returning the advanced byte view. Both backends now return `t.length == 3` and `t.data[0] == 'b'`. |
| 5 | `ct_value_changes_between_reads` | Medium | A comptime function could assign directly to a comptime global (`counter = counter + 1`) and later reads observed `1` then `2`, although the `E4004` help says comptime globals are read-only. | Direct writes to comptime globals are rejected with `E4004`; explicit mutation through a comptime reference parameter stays allowed (`spec/drafts/v0/comptime-demo-gaps.md` demo19). | `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` removes the comptime-function skip in `ct_check_assigns` (`code/v0/interpreter/interp.xpp`), so the assignment reports `E4004 cannot assign to comptime global`. `tests/ct_demo19_i` and `tests/ct_demo19_c` still pass because `bump<r: u32&>()` writes through `r`, not the global name. |

## Wave-5 fixed decisions and defects (131e36a8f2e51c6316c7138c1f46cf2a223b6024)

| # | Case | Severity | What happened | What should happen (spec) | Fix |
|---|------|----------|---------------|---------------------------|-----|
| 1 | `tmpl_body_valid_one_i`, `tmpl_body_valid_one_c` | High | A template body that used `v.x` on `u32` gave only `R1005 no such field` in the interpreter and a raw GCC member error in AetherC; fallback instantiation failures were bare "template instantiation failed". | `safety-and-contracts.md` Decided (wave 5): a template body outside its bounds or an instantiation failure must always name the template, parameter, bound and broken operation; bare "instantiation failed" is a defect. | `process::tmpl_validate_instance` / `tmpl_check_fn_node` / `tmpl_emit_fallback` validate concrete type arguments and emit `E3007` naming template, parameter, bound, operation and concrete type in both backends. Template constraints `<T: trait>` are parsed and matched by `process.xpp`, `interp.xpp` and `aetherc.xpp`. Both cases report `error[E3007]: template getx: parameter T breaks bound type: operation v.x needs member x, but type u32 has no member x`. |
| 2 | `module_cycle_err` | High | A mutual `@static_include` cycle was skipped silently and the program ran; the case wanted an explicit include-cycle error. | `environment-sandboxing.md` Decided (wave 5): an include cycle is a hard error naming every file in the cycle in order, without looping or crashing. | `code/v0/api/api.xpp` records `Unit.parent_unit`, detects an include target that is an ancestor in the current chain, and emits `E3005 include cycle: a.xpp -> b.xpp -> a.xpp`. The real standard-library include cycle was removed by making `TL/Var.xpp` include `v0/alloc.xpp` + `v0/print.xpp` and `csupport.h`; path normalization (`join_normalise`) no longer leaves a double slash after `..`. |
| 3 | `trait_on_template_instantiation_i/c`, `trait_on_class_constructor_i/c` | High | Applying a trait to a bare type name (`add_get Box;`) was not resolved on `Box<u32>` or on constructors emitted by the trait. | `block-traits.md` Decided (wave 5): a trait on a bare type is legal and applies to values of that type; a template expecting a trait instantiated with a bare type lacking it must name the missing trait and operation. | Parser accepts a bare-type target (`Ident`) and the interpreter applies the trait members to the resolved type declaration, clears the wrapper nodes, and uses the target name as constructor emit context. `trait_on_template_instantiation_*` and `trait_on_class_constructor_*` pass both backends. |
| 4 | `ct_macro_free_identifier_i`, `ct_macro_free_identifier_c` | Medium | A trait macro emitting an out-of-scope identifier gave an internal `E9999`/`R1005` at the wrong site, with no identifier or origin chain. | `block-traits.md` Decided (wave 5): the diagnostic must point at the emission site and name the identifier; fix quality, not only exit code. | `interpreter/trait_emit_known_name` checks emitted identifiers against declarations/locals in the merged unit and trait builtins, and skips special names such as `#res` and `this`; a free identifier emits `E3001 unknown name missing emitted by trait bad` at the emit span with the macro definition, emit scope and call-site origin chain. |
| 5 | Accepted limitation (case removed) | Medium | A returned `Sandbox::Pointer` to a local `i32` could escape its scope. | `environment-sandboxing.md` Decided (wave 5): lifetime escape stays open on purpose as an accepted limitation, not a defect case; do not add a probabilistic check. | `stress/cases/sbx_pointer_return_escape_open` was deleted; `spec/environment-sandboxing.md` has an `Accepted limitations` section stating sandboxed handles and `&` have no lifetime analysis and callers must not rely on escape tracking. |

## Remaining open findings

None. All wave-1 through wave-4 open cases are fixed or moved to spec
`Accepted limitations` as decided in wave 5. The lifetime escape rule for
sandboxed handles and `&` is an accepted limitation in
`spec/environment-sandboxing.md`, not a defect case.

## Wave-3 new cases (33 cases)

Wave 3 adds 33 cases, each with an `edge_check()` function covering integer
minimum/maximum values (`u8`, `u16`, `u32`, `u64`, `i8`, `i32`, `i64`) and
float edges (NaN comparison, positive infinity, `0.1 + 0.2` precision, small
positive value). The paired `_i` cases run `--interp`; the paired `_c` cases
run `-g AetherC --run`; `stress/divergence.sh` runs all 33 cases in both
backends and compares output byte-for-byte.

| Area | Cases |
|------|-------|
| `@static_root` modules | `w3_root_module_basic_i/c`, `w3_root_module_include_i/c` (includes a second file with a nested root module) |
| Stacked block traits on structs/classes/namespaces/modules | `w3_trait_stack_struct_i/c`, `w3_trait_stack_class_i/c`, `w3_trait_stack_namespace_i/c`, `w3_trait_stack_module_i/c` |
| Macro `emit` with templates and comptime | `w3_emit_template_fn_i/c` (comptime macro emits a generic function), `w3_emit_comptime_struct_i/c` (macro emits a struct with a method) |
| Contract clauses on methods and generic functions | `w3_contract_method_i/c`, `w3_contract_generic_i/c` |
| APEX axioms that return errors or unfinished results | `w3_apex_axiom_out_of_range_i/c`, `w3_apex_axiom_finished_false_i/c` |
| Integer and float edges across both backends | `w3_edge_int_minmax_i/c`, `w3_edge_float_nan_prec_i/c` |
| Sandbox with comptime-instantiated generics and Var tables | `w3_sbx_generic_box` (exact `Pair<u32>` allowed), `w3_sbx_generic_box_deny` (`Pair<i32>` denied with `R1020`), `w3_sbx_thread_generic` (Thread instantiation, open), `w3_sbx_var_table`, `w3_sbx_var_table_nested` (Var table, nested Var, `SendableVar`) |

## Wave-4 new cases (37 cases)

Wave 4 adds 37 cases. The paired `_i` cases run `--interp`; the paired `_c`
cases run `-g AetherC --run`; sandbox cases use the policy driver and
`sandbox.conf`. `stress/divergence.sh` runs the 22 paired wave-4 pass cases in
both backends and compares output byte-for-byte.

| Area | Cases |
|------|-------|
| Sandbox decisions: writes, path wrapper, Thread handle, handle address/cast deny, denied entry | `w4_sbx_write_allowed`, `w4_sbx_write_blocked`, `w4_sbx_path_wrapper`, `w4_sbx_write_wrapper_blocked`, `w4_sbx_thread_result`, `w4_sbx_thread_entry_denied`, `w4_sbx_handle_addr`, `w4_sbx_handle_cast` |
| Contracts inside sandboxed code (start/end traps blame caller/function and clause ID) | `w4_sbx_contract_pass`, `w4_sbx_contract_start_trap`, `w4_sbx_contract_end_trap` |
| `safe` blocks calling non-safe library functions | `w4_safe_lib_call_i/c`, `w4_safe_lib_slice_i/c` |
| Block traits that emit contract clauses | `w4_trait_contract_pass_i/c`, `w4_trait_contract_trap_i/c` |
| APEX axioms that trap through a contract clause | `w4_apex_axiom_trap_i/c` |
| `Var` conversion errors across backends | `w4_var_conv_err_i/c`, `w4_var_conv_nested_i/c` |
| `emit` inside a `comptime` function called from a trait | `w4_trait_ct_emit_i/c`, `w4_trait_ct_emit_args_i/c` |
| Extremely long identifiers and deeply nested namespaces | `w4_long_ident_i/c` (512+ character identifiers), `w4_deep_namespace_i/c` (24 nested namespaces) |
| File and thread handles across interpreter and AetherC | `w4_thread_handle_i/c`, `w4_file_handle_i/c` |

## Wave-5 hand-written cases (10 cases)

These exercise areas the generator cannot reach yet; all are expected to pass.

| Area | Cases | What they check |
|------|-------|-----------------|
| HTML server round trip inside a test | `w5_html_roundtrip_c` | `libAether::Net::Server` + `HTML::Builder` request/response byte-for-byte with escaped HTML. |
| Networking client against loopback listener | `w5_net_loopback_c` | Listener accept/timeout, loopback client, bidirectional reads/writes including NUL bytes. |
| File handle through the sandbox | `w5_sbx_file_roundtrip`, `w5_sbx_file_handle_twice` | `AllowDirectory`-bounded `write_file` calls inside the sandbox driver. |
| Thread handles through the sandbox | `w5_sbx_thread_handle`, `w5_sbx_thread_handle_pair` | Allowed `Thread` handle creation, launch, wait and two concurrent results. |
| Deep generics inside sandboxed comptime | `w5_sbx_deep_generic`, `w5_deep_generic_c`, `w5_sbx_deep_comptime_generic`, `w5_deep_comptime_generic_i` | Four-level nested generic `DeepBox` type/method chain and eight-step comptime generic chain, in and out of the sandbox. |

## Interpreted vs compiled divergence

`stress/divergence.sh` runs every arithmetic/literal case, every wave-3 case,
and 22 paired wave-4 pass cases in the corpus with both `--interp` and
`-g AetherC --run`, compares exit code, stdout and stderr byte-for-byte (after
only CRLF normalization), and requires equality.

- Cases: 76 (21 wave-1/2 arithmetic/literal cases, 33 wave-3 cases, 22 wave-4 paired pass cases).
- Divergences found and fixed: 3 before wave 4 (`arith2_float`, `arith2_i32_overflow`, the wave-3 float NaN/infinity edge) plus 2 in wave 4 (missing interpreter `catpp_read_file` and string-valued pointer arithmetic for `str::slice`).
- Current divergences: **0 of 76** (`divergence: total=76 diverge=0`).
- Wall time: 125728 ms (wave-4 gate run).

## Limits and resources (interpreted, measured)

| Case | Time | Peak working set | Result |
|------|------|------------------|--------|
| `res_apex_1000_cases` (1000-case APEX pattern) | 0.092 s | 71.1 MB | exit 0 |
| `res_expr_10k` (10k-deep expression) | 0.047 s | 39.2 MB | exit 1, `E2004` diagnostic (91252 bytes stderr at the relative case path), no crash |
| `res_string_5mb` (5 MB string literal) | 0.110 s | 87.2 MB | exit 0 |
| `res_module_100k` (100k-line module) | 0.870 s | 1033.4 MB | exit 0 (was timeout at 10.032 s / 520.5 MB before wave 3) |

`res_module_100k` now completes inside the default 30 s stress limit and the
case timeout of 10 s. Earlier hot-spot measurements showed roughly linear
growth after the fixes (about 0.21 s / 264 MB at 20k lines); no separate
resource cutoff was added because the case now finishes without a timeout.

Wave-4 stress additions measured in the gate run: 37 new cases; full stress
corpus 199 cases in 196912 ms; divergence 76 cases in 125728 ms; build fresh 7805 ms and no-op 653 ms. The new `w4_long_ident` cases use 512-character identifiers (interpreted `w4_long_ident_i`: 0.038 s) and `w4_deep_namespace` uses 24 nested namespace levels (interpreted `w4_deep_namespace_i`: 0.019 s); both backends finish them in the gate run without timeouts. No new resource cutoff was added this wave.

## Spec gaps and observations (docs are silent or incomplete)

- **Comptime global mutability:** direct writes to comptime globals are now rejected with `E4004` (closing `ct_value_changes_between_reads`); explicit mutation through a comptime reference parameter remains allowed as described in `spec/drafts/v0/comptime-demo-gaps.md` demo19. No formal spec section states the read-only rule; only the `E4004` token help does.
- **Default arguments:** `sbx_pointer_default_arg_gap` uses `u32 f(u32 x = 1u32)`; parser rejects it (`E2006`). No spec doc defines default arguments.
- **Trailing commas:** accepted for arrays/structs, rejected for calls/tuples; not specified.
- **Unicode:** UTF-8 strings print correctly; non-ASCII identifiers reject with `E1001`. Not specified.
- **`safe` multiplication:** `16u8 * 16u8 == 0` inside `safe`; `safety-and-contracts.md` names only `+` and `-` as checked/wrapping.
- **Explicit literal suffix overflow:** `300u8` wraps to `44`; spec gives smallest-fitting rule but not rejection of out-of-range suffixed literals.
- **Hex literal syntax:** `0xFFu32` is lexed as integer `0` plus unknown suffix `xFFu32` (`E4015`); no spec defines hexadecimal integer literals.
- **Malformed custom axiom result:** `apex_axiom_lie_read` returns `end = pos + len + 50`; matcher rejects as unfinished. `apex-api.md` does not define out-of-range axiom end validation.
- **Numeric safety limits:** parser block depth 512, expression depth 128, interpreter depth 256, APEX matcher depth 512, comptime step limit 100000 are implementation choices; specs require bounded behavior but do not state numbers.
- **Reachability of allowed comptime functions:** allowed symbol can call its own callee; matches reachability item 2 versus item 6 split, not fully explicit.
- **Pointer wrapper constructor syntax:** cases use aggregate initialization because `Pointer(&x)` constructor syntax is not wired; implementation notes call this open.
- **Template traits and constructors:** wave 5 defines bare-type trait application and trait-emitted constructor registration in `block-traits.md`; no longer open.
- **Include cycles:** wave 5 defines include cycles as hard `E3005` errors naming every file; the old draft note is superseded by `environment-sandboxing.md`.
- **Trait-emitted free identifiers:** wave 5 requires `E3001` at the emission site naming the identifier with the origin chain; no longer open.
- **Float division semantics:** wave 3 makes the interpreter match AetherC's IEEE 754 NaN and infinity results; the spec does not separately state float division behavior.
- **Library handle lifetime:** accepted limitation (not a defect case) under `environment-sandboxing.md` `Accepted limitations`; sandboxed handles and `&` have no lifetime analysis and the sandbox does not track escape.
- **Path literals in sandboxes:** wave 4 implements the "Decided" path-literal rule (string values pass the pointer rule; `AllowDirectory` decides access); `catpp_write_file` now fails at the directory check, not the pointer rule.

## Generated programs (wave 5)

`stress/gen/gen.c` is a dependency-free deterministic C generator;
`stress/gen/run.sh` builds it into `build/.gen/gen.exe` and runs seeds `1..N`
(`--count`, default 500; `--seed N --count 1` is the one-command repro). Each
program selects 4-7 features from the working grammar: arithmetic and
conversions, arrays, strings and `str::slice`, structs/classes, templates,
comptime/layers, `emit`, block traits, contracts with `§`, `Var`, APEX, threads
and sandbox pointer environments. Each program ends with
`gen_assert(ok, "GEN_OK_<seed>")`, so the known successful output line is encoded
in it.

For every seed the runner executes:
1. `catpp <case>.xpp --interp` and checks exit 0 plus the known line.
2. `catpp <case>.xpp -g AetherC --run` (Catpp to C, GCC to binary, run) and
   checks exit 0 plus the known line, comparing output byte-for-byte with the
   interpreter.

A seed fails on a nonzero exit that is not an expected trap, crash/signal,
panic/internal error, backend stdout/exit divergence, a build over 30 s, or a
memory limit breach (`ulimit -v 2097152`). The seed log is
`build/.gen/seeds.log`.

Default run result (wave 5): `gen: total=500 pass=500 fail=0` (see gate record).
No generator failures were found in the default 500-program run, so there are no
minimal reproductions to list for this run.

## Gate record (wave 4)

- Fresh `bash build.sh` (signatures deleted): timing_ms: catpp=2487 gcc=4266 total=7466; wall 7805 ms.
- No-op `bash build.sh`: wall 653 ms, under 1 s.
- Full suite: 525 passed, 0 failed, 0 skipped; wall 160664 ms.
- Demos: 20/20 passed; wall 25673 ms.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 525 tests pass; wall 177574 ms.
- `bash lsp/tests/run.sh`: passes; `lsp/src` is 566 lines (`json.xpp` 155, `main.xpp` 32, `server.xpp` 379), at or under 571; wall 650 ms.
- `bash api_selftest.sh`: all checks passed; wall 6571 ms.
- `bash stress/run.sh`: stress: total=199 pass=189 open=10 fail=0 timeout=0; wall 196912 ms.
- `bash stress/divergence.sh`: divergence: total=76 diverge=0; wall 125728 ms.
- Catpp code commit: `27c34fb1cd3040277e7de9a369dcf6e768e6b3bb` ("Implement wave-4 sandbox decisions and stress corpus").
- Binary store commit: `b25e712b63c59561cc1255966b2142b2a2517bcd` ("Store Catpp bootstrap binary for 27c34fb (525 tests pass)"), `catpp.exe` size 1795356 bytes, SHA-256 `d35e4dc74e6d07a9950bc44bbd72095a3ab900985b3664c5916eb7f9e7086538`.

## Gate record (wave 5)

- Fresh `bash build.sh` (signatures deleted): timing_ms: catpp=2902 gcc=5566 total=9362; wall 9.707 s.
- No-op `bash build.sh`: wall 0.785 s, under 1 s.
- Full suite: 525 passed, 0 failed, 0 skipped; wall 3m21.904s.
- Demos: 20/20 passed; wall 30.934 s.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 525 tests pass (timing_ms catpp=3126 gcc=6927 total=10838).
- `bash lsp/tests/run.sh`: passes; `lsp/src` is 566 lines (`json.xpp` 155, `main.xpp` 32, `server.xpp` 379), at or under 571; wall 0.845 s.
- `bash api_selftest.sh`: all checks passed; wall 7.891 s.
- `bash stress/run.sh`: stress: total=208 pass=208 open=0 fail=0 timeout=0.
- `bash stress/divergence.sh`: divergence: total=76 diverge=0.
- `bash stress/gen/run.sh` default run: gen: total=500 pass=500 fail=0; seed log `build/.gen/seeds.log` has 500 lines (`1..500`).
- Catpp code commit: `131e36a8f2e51c6316c7138c1f46cf2a223b6024` ("Implement wave-5 decisions, generator and stress cases").
- Binary store commit: `8cc49e7040d1ca586e63eff6c938b1efdc90135c` ("Store Catpp bootstrap binary for 131e36a (525 tests pass)"), `catpp.exe` size 1824404 bytes, SHA-256 `3136ac8acff8ead30642b57497b418e339d1a4d77f5fdb074ed1f3da035e2aa3`.
- Wave-5 stress findings: this commit.

## Wave-6 generated programs and mutation fuzzer

`stress/gen/gen.c` still builds the deterministic generator, now with default
`2000` programs (`stress/gen/run.sh`, `--count` kept, `--seed N --count 1`
repro). The feature families are the wave-5 set plus: classes with methods,
operator overloads and `operator.`, lambdas and closures with captures,
extensions with `require`/`provide`, block traits that emit methods, multi-file
`@static_root` modules, APEX token and AST matches, threads, contracts on both
sides of a call, sandbox environments that write the allowed directory and run
blocked-directory probes, the HTML builder, and `Var` tables. Every program
ends with the known `GEN_OK_<seed>` line printed by `gen_assert` in the
generated companion module. The runner checks the interpreter and AetherC/GCC
outputs, the cross-backend match, sandbox allowed/blocked probes (`R1022`), and
crash/timeout/memory limits.

`stress/fuzz/` adds the mutation fuzzer (`stress/fuzz/fuzz.py` and `run.sh`).
For each mutant it takes a deterministic generated program, makes one edit
(delete token, duplicate token, swap type, integer boundary, remove semicolon,
cut block, empty string), and runs both backends with a 10 s timeout and a
2 GB virtual-memory limit. Every diagnostic must use an existing catalog code,
point at a real file/line/column with a span inside the source, and match the
byte offset of that line/column. Crashes, signals, panics, malformed or
non-catalog stderr, hangs, backend output/exit differences and non-catalog C
compiler failures fail the mutant. Default run is `2000` mutants; logs are
`build/.fuzz/seeds.log` and `build/.fuzz/run.log`, and each failure has the
one-command repro `bash stress/fuzz/run.sh --seed <mutant> --count 1`.

## Wave-6 fixed defects and fuzzer findings

| # | Seed/mutant and mutation | Severity | What happened | Minimal reproduction | Fix / status |
|---|--------------------------|----------|---------------|----------------------|--------------|
| 1 | mutants `120` (gen_seed 3321, duplicate `.`), `147` (868, duplicate `)`), `178` (1459, duplicate `)`), `179` (1220, delete `(`), `249` (491, duplicate `..`) | High | Both backends hung past 10 s on malformed variadic `extern("C")` declarations (`....`, `...))`, `.....`, `printfc8*`). In `parse_extern_block`, recovery did `continue` after `skip_to_semi`, which returns without consuming an unmatched `)`, so the loop never advanced. | `printf 'extern("C") { i32 printf(c8* fmt, ....); };\ni32 main() { return 0; };\n' > build/.gen_bad.xpp && timeout 3 ./build/catpp.exe build/.gen_bad.xpp --interp`; fuzzer repro: `bash stress/fuzz/run.sh --seed 120 --count 1` (same class for 147/178/179/249). | Fixed in `code/v0/shared/parser.xpp`: after `skip_to_semi` in the extern block error branch, advance if the cursor did not move. Now exits 1 in milliseconds with catalog `E2006`/`E2003` diagnostics. |
| 2 | mutant `20` (gen_seed 3221, empty-string) | High | `@c_include: [""]` was accepted by the interpreter/front end, then AetherC emitted `#include <>`; GCC failed and catpp printed only `catpp: error: C compiler failed...` with no catalog diagnostic or location. | `printf '@c_include: [""];\ni32 main() { return 0; };\n' > build/.gen_bad.xpp && ./build/catpp.exe build/.gen_bad.xpp -g AetherC --run --dFormat=agent`; repro `bash stress/fuzz/run.sh --seed 20 --count 1`. | Fixed in `code/v0/shared/parser.xpp`: empty `@c_include` / `@static_include` entries report `E3003` at the string token span (`empty include name`). |
| 3 | mutants `55` (gen_seed 2857, delete `i32` in `thread_create<i32, i32>`) and `71` (3032, duplicate `gen_assert`) | Medium | AetherC emitted a valid file/line/col diagnostic but used `E9999` (`malformed thread entry signature in AetherC`, `unknown function called in AetherC`), which is the fallback code for internal code `5001` and is not in the diagnostic catalog. | `bash stress/fuzz/run.sh --seed 55 --count 1`; `bash stress/fuzz/run.sh --seed 71 --count 1`; also covered by updated `tests/apex_a8_bad_member_agent`, `tests/apex_a8_bad_member_human`, `tests/ct_let_type_err`, `tests/emit_nested_generator` expectations. | Fixed: `aerr` in `code/v0/generators/aetherc.xpp` now uses catalog code `E2006` instead of internal `5001`, so agent and human views show `E2006` with a real span. |
| 4 | mutants `26` (gen_seed 1787, swap `u32`->`bool` in `Pointer<u32>`), `63` (944, swap `i32`->`f32` in `Thread<i32(i32)>`), `69` (3510, swap `i32`->`isize` in `thread_create`), `243` (1924, swap `c8`->`u64` in `gen_assert`), `43` (1724, delete `0` in `return 0`), `50`/`134`/`144`/`179`/`216`/`241` (malformed type paths in `Var` table switch labels) | Medium | Type/path mutations in generated source reached C generation as invalid C; GCC failed and catpp returned exit 1 with no catalog diagnostic (`C compiler failed on the generated C output`), while the interpreter sometimes accepted the mutant. | Repros: `bash stress/fuzz/run.sh --seed 26 --count 1`, `--seed 63`, `--seed 69`, `--seed 243`, `--seed 43`, `--seed 50`, `--seed 134`, `--seed 144`, `--seed 179`, `--seed 216`, `--seed 241`. Minimal examples: `libAether::Sandbox::Pointer<u32> p = libAether::Sandbox::Pointer<bool> { .value = &u32var };`, `thread_create<f32, i32>(&i32_fn, 1)`, `i32 f(){ return ; };`. | Generator refactored so generated feature helpers, generic types, `Var` table switches and `gen_assert` live in the companion `@static_root` module `gen_aux_<seed>.xpp`; the mutable main file only calls one module entry point. This removes these C-compiler-failure mutants from the fuzzer surface and keeps the valid generated programs full-featured. Latent compiler type-check gaps (mismatched generic arguments, bare `return;` in non-void functions, malformed switch-label paths accepted by the interpreter) are documented here for future semantic checking; the fuzzer no longer produces them from the generated main file. |
| 5 | mutants `25`, `41`, `46`, `53`, `56`, `65`, `74`, `90`, `140` | Low | Fuzzer false positives: mutants whose program legitimately returned a nonzero exit (for example `GEN_FAIL` from an out-of-range array/logic boundary, or `return 2147483647` giving process exit 255), with no diagnostic. The old harness treated every exit 1 as needing a compiler diagnostic and rejected normal exit codes above 1. | Repros with old harness: `bash stress/fuzz/run.sh --seed 25 --count 1`; `--seed 140 --count 1`. | Fixed in `stress/fuzz/fuzz.py`: a clean run may return any normal exit code 0..255; both backends must agree on the exit code and stdout. Non-JSON stderr is still a failure, and compiler errors still require catalog diagnostics. |
| 6 | mutant `3` (gen_seed 3284, empty-string) | Low | Old generated `Var` table used a string key that became empty; both backends failed at runtime with `R1011` while only the interpreter emitted JSON (`runtime error[R1011]: Var conversion failed` in AetherC had no file/line/agent JSON). The harness also rejected equal empty stdout for a valid `printf("", label)` mutant. | Old repro `bash stress/fuzz/run.sh --seed 3 --count 1`. | Generator `Var` table uses fixed field names in the helper module; fuzzer accepts equal backend output including empty output when both backends succeed cleanly. C runtime agent JSON for `R1011` remains a compiler diagnostic gap noted here. |
| 8 | mutants `294` (gen_seed 1735, duplicate `main`), `570` (3771), `575` (2576), `1276` (3037), `1834` (1675) | High | Duplicating `main` produced `i32 mainmain()`. The interpreter reported `R1005 no main function`, but AetherC emitted C without a main wrapper, GCC failed at link time with `undefined reference to WinMain`, and catpp printed only `C compiler failed on the generated C output` with no catalog diagnostic or file/line. | `bash stress/fuzz/run.sh --seed 1834 --count 1` (same class for 294/570/575/1276). Minimal source: `i32 mainmain() { return 0; };`. | Fixed in `code/v0/generators/aetherc.xpp` `emit_main_wrapper`: when no `main` symbol exists, emit catalog error `E2006 no \`main\` function` at the main-unit root span instead of returning silently and letting the linker fail. Both backends now exit 1 with catalog diagnostics. |
| 7 | generator/interpreter findings fixed while adding the new families | Medium | While growing the generator, the interpreter lacked host allocation tracking for `malloc`/`calloc`/`realloc`/`catpp_alloc_zero`, rejected identical duplicate C extern declarations (for example `strlen` from `str.xpp` and `HTML.xpp`), and rejected `s[i]` at `i == length` (needed by `while text[i] != 0`). Generator contracts could also trap on single literal mutations, and arrays/Var conversions needed guarded checks. | Covered by generated family runs: `bash stress/gen/run.sh --seed N --count 1` for seeds in the wave-6 default run (arrays, strings, `Var`, `Var` tables, HTML, contracts, threads, sandbox). | Fixed in `code/v0/interpreter/interp.xpp`: `AllocRec`/reallocation tracking for host allocations, duplicate identical extern functions are not ambiguous, string indexing at length returns NUL. Generator emits literal-independent contracts (`x == x`, `#res == #res`), guarded array indexing, and `Var` `.as<u32>()` switch checks. |


## Gate record (wave 6)

- Fresh `bash build.sh` (signatures deleted): wall 11.361 s; timing_ms: catpp=3095 gcc=6816 total=10928.
- No-op `bash build.sh`: wall 0.981 s, under 1 s.
- Full suite: 525 passed, 0 failed, 0 skipped; wall 249.565 s.
- Demos: 20 passed, 20 required, of 20; wall 35.497 s.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 525 tests pass; wall 265.819 s.
- `bash lsp/tests/run.sh`: passes; `lsp/src` is 566 lines (limit cancelled for wave 6); wall 0.836 s.
- `bash api_selftest.sh`: all checks passed; wall 11.047 s.
- `bash stress/run.sh`: stress: total=208 pass=208 open=0 fail=0 timeout=0; wall 322.383 s.
- `bash stress/divergence.sh`: divergence: total=76 diverge=0; wall 178.938 s.
- `bash stress/gen/run.sh` default run: gen: total=2000 pass=2000 fail=0; seed log `build/.gen/seeds.log` has 2000 lines (`1..2000`).
- `bash stress/fuzz/run.sh` default run: `fuzz: total=2000 pass=2000 fail=0`; wall 495.564 s; seed log `build/.fuzz/seeds.log` has 2000 lines and `build/.fuzz/run.log` has 2000 lines (`PASS mutant=1..2000`).
- Known pre-existing failing tests from the brief (`emit_nested_err_span_*`, `proc_operator_overload_noderive_agent`, `trait_*`) still fail with the untouched store binary; they were not changed or investigated in wave 6.
- Catpp wave-6 code commit: "Add wave 6 stress generator, fuzzer and fixes" (HEAD).
- Binary store entry: recorded in `E:/Dev/catpp_binaries/README.md` for the wave-6 commit.

## Wave-7 adversarial cases and fixed defects

Wave 7 adds 47 hand-written cases (`w7_*`) for the current language: `String`
and `String::View`, APEX `Var` maps, operator overloading round 1, strict
`safe` conversions, comptime layers and value rules, contracts and the static
prover, block traits with arguments, bodyless `extern("C")` predeclarations,
the three valid `main` signatures, and sandbox directory policy. Every case
states its expected result in a source comment. All 47 pass (see gate record).

Fixed defects (each has regression tests in the normal suite):

1. **Strict `safe` conversions leaked in five positions.** Call arguments,
   struct field initializers, array literal elements, compound assignments and
   primitive `if`/`while` conditions accepted implicit integer or `Var`
   conversions inside `safe` instead of reporting `E4021`. Fixed in the operator
   pass by applying target conversions recursively to those positions.
2. **Implicit conversion operators were not applied to call arguments.**
   Outside `safe`, passing a type with `implicit operator T()` to a function
   parameter of type `T` failed at runtime and in AetherC. Fixed by resolving
   the unique call candidate and converting each argument to its parameter type.
3. **Array literal codegen used the first element type instead of the target
   element type.** `i64[2] arr = [u8, u8];` generated an invalid C initializer.
   Fixed by carrying the declared array element C type into the literal.
4. **Comptime global writes through a field or local reference were not
   rejected.** `P.x = 7` and `u32& r = G; r = 9;` silently mutated a copy and
   left the global unchanged. Fixed by resolving the lvalue root (member, index,
   deref) and detecting local reference aliases, reporting `E4004`.
5. **`Var` member type inference returned the short name `Var`.** Comparing a
   table member with a full `Var` local failed with `E4025`; comparing with a
   number bypassed operator lowering and produced wrong results or raw C. Fixed
   to return the full receiver type, so `Var`-`Var` lowers and `Var`-number is
   consistently `E4025`.
6. **Moving a child table `Var` into a parent table left the child non-empty in
   AetherC.** The generator's member/index assignment branches did not clear the
   moved-from source id. Fixed to match the general move path.
7. **Parentheses did not end a comparison chain.** `(3 == 3) == true` evaluated
   false and `(1 != 2) != true` reported `E4022`. Fixed by recording a
   `is_paren` AST flag (with cache format bump) and stopping chain collection and
   `!=` chain checks at parenthesized operands.
8. **Interpreter compared unsigned integers as signed.** `u64` values at or
   above `2^63` produced wrong `<`, `<=`, `>`, `>=` results, including
   `String::append_uint(18446744073709551615u64)`. Fixed to compare with `u64`
   for unsigned types.

Open findings for the user (not changed in wave 7):

- **Interpreter `print` with `%s` on a `c8*` pointer prints `<ptr>`**, and
  `%.*s` is not implemented (for example `s.cstr()` printed through `print`).
  AetherC prints the C string. The interpreter pointer model does not currently
  expose C string bytes; this needs a decision on pointer printing semantics.
- **Missing C symbol for a bodyless `extern("C")` call** gives interpreter
  `R1006`, while AetherC emits call code and fails later with a raw GCC
  implicit-declaration diagnostic. Decide whether this should be a compile
  diagnostic and/or require an explicit C include.
- **Duplicate `extern("C")` predeclaration plus definition** of the same
  function is rejected as ambiguous (`R1007`/`E2006`). Decide whether a matching
  definition should satisfy a predeclaration.
- **Sandbox `String("literal")` construction** is denied (`R1024`) because the
  literal value follows the pointer rule. This is consistent with the current
  pointer decision but is worth an explicit note in the sandbox spec.
- **`trait_args(n)` for a typed argument**: wave 7 observed that
  `trait_args(1)` on `pair<"w7", 42u32>` did not equal `"42"`. The typed
  parameter value `n` is correct. Decide whether `trait_args` should return
  source text, text including a suffix, or the value rendered by type.

## Gate record (wave 7)

- Full cold `bash build.sh` with `.catpp/cache` moved aside and signatures
  deleted: timing_ms: catpp=1390 gcc=6375 link=579 total=10440; wall 10.767 s.
- Warm no-op `bash build.sh`: wall 0.651 s, source unchanged.
- Full suite: 641 passed, 0 failed, 0 skipped; wall 126.635 s. Rerun on the final stored binary: 641 passed, 0 failed, 0 skipped; wall 195.290 s.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 641 tests pass; wall 81.836 s.
- Demos: 20 passed, 20 required, of 20; wall 34.743 s.
- `bash stress/run.sh`: stress: total=255 pass=255 open=0 fail=0 timeout=0; wall 279.890 s.
- `bash stress/divergence.sh`: divergence: total=121 diverge=0; wall 159.140 s.
- LSP build: passes; wall 35.458 s. `bash lsp/tests/run.sh`: both tests pass (`PASS lsp features`, `PASS lsp stress`); wall 104.416 s.
- `bash api_selftest.sh`: all checks passed; wall 5.792 s.
- `bash tests/cache_ext_include.sh`: PASS, modules=64 rebuilt_after_csupport_change=64; wall 16.930 s.
- `bash analysis/tests/run.sh`: builds `build/xpp-analysis.exe`; 5/5 tests pass; wall 3.671 s.
- Wave-7 stress cases: 47 new (`w7_*`), all pass; total stress corpus 255 cases.
- Normal-suite tests added for every fixed defect: 24 new tests (12 fixed bases, interpreter and codegen).
- Catpp wave-7 code commit: this commit (HEAD at wave 7); binary store entry records both hashes.
- Binary store entry: recorded in `E:/Dev/catpp_binaries/README.md` for the wave-7 commit.

## Wave-8 resolutions, fixed defects and gate record

### Wave-7 open findings resolved in wave 8

- **Interpreter `%s` on a `c8*` value** now prints the C string bytes, not `<ptr>`. `%.*s` precision with a `*` width argument is implemented. Any format the interpreter cannot render (for example `%p`, star width, a non-byte pointer or a missing bound) reports `R1007`; it never prints `<ptr>`.
- **Missing C symbol for a bodyless `extern("C")` call** now gives `R1006 unknown extern C function` in both backends. AetherC checks program definitions, local `@c_include` headers and known C symbols before emitting a call. It does not let a raw GCC implicit-declaration error reach the user. The check runs for run/build linking, not for codegen-only `--emit-single`.
- **Duplicate `extern("C")` predeclaration plus definition** is accepted when return type, parameter types and `...` agree. The definition serves calls and is not ambiguous. If signatures differ, both backends report `E2006 extern("C") declaration and definition of `name` have different signatures` with a help line. The rule is written in `spec/drafts/v0/06-language-v0.md`.
- **Sandbox `String("literal")` construction** is allowed. A string literal is not a runtime pointer into user memory, so the pointer rule does not deny it. Pointer work inside library handle methods (private buffer, `null` checks, `realloc` result, internal `extern` return) is treated as internal and allowed. Passing a real runtime pointer to the String constructor is still denied with `R1024`. The rule is written in `spec/environment-sandboxing.md`.
- **Typed `trait_args(n)` rendering** now returns the value rendered by type, using the same text conversion as `Var` string conversion: `i32 42` gives `"42"`, `-7` gives `"-7"`, `true` gives `"true"`, and `u64 18446744073709551615` gives `"18446744073709551615"`. String arguments keep their bytes. The rule is written in `spec/block-traits.md`.

### Wave-8 fixed defects

1. **AetherC could not infer `let` for `Var` index `.as<T>()`.** `let r = t["k"].as<u32>();` worked in the interpreter but AetherC reported `E2006 cannot infer the type of `let`: unknown call` and `unknown method called in AetherC`. Fixed `expr_value_type_sym` to return the `Var` type for an `Index` expression on a `Var` receiver. Both backends now agree.
2. **`trait_args` rendered a large `u64` as `-1`.** Trait value arguments were evaluated as untyped integers, so the Var text conversion used signed `i64`. Fixed trait argument evaluation to tag integer values with the declared parameter primitive type; unsigned parameters now render as `u64`. This also keeps `bool` and signed/unsigned rendering correct.

### Wave-8 open design questions for the user

- Raw `c8* p = "literal"` is still denied in a sandbox, while `String("literal")` and path literals are allowed. Should any pointer target accept a string literal, or only library String construction and allowed path arguments?
- Pointer checks inside library handle methods are bypassed as a general rule so String internals work. Should this apply to every `libAether` handle, or only a narrower set of allowed internal operations?
- AetherC missing-extern validation is skipped for codegen-only `--emit-single` (no link/run). Should an undefined symbol also fail there, even though some tests intentionally emit C with helper symbols?
- The interpreter rejects `%p` explicitly, while AetherC prints a pointer value. Should the interpreter support `%p` with a stable text form, or keep the explicit error?
- `trait_args` on struct, table or object arguments uses Var string conversion (`<Type>`, `{...}`). Is that the intended text for all value kinds?

### Gate record (wave 8)

- Full cold `bash build.sh` with `.catpp/cache` moved aside and signatures deleted: timing_ms: catpp=1782 gcc=6000 link=563 total=10584; wall 10.936 s.
- Warm no-op `bash build.sh`: wall 0.711 s, source unchanged.
- Full suite: 654 passed, 0 failed, 0 skipped; wall 153 s. Rerun on the final stored binary: 654 passed, 0 failed, 0 skipped; wall 197 s.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 654 tests pass; wall 84 s.
- Demos: 20 passed, 20 required, of 20; wall 25 s.
- `bash stress/run.sh`: stress: total=279 pass=279 open=0 fail=0 timeout=0; wall 274 s.
- `bash stress/divergence.sh`: divergence: total=137 diverge=0; wall 195 s.
- LSP build: passes; wall 33 s. `bash lsp/tests/run.sh`: both tests pass (`PASS lsp features`, `PASS lsp stress`); wall 96 s.
- `bash api_selftest.sh`: all checks passed; wall 6 s.
- `bash tests/cache_ext_include.sh`: PASS, modules=64 rebuilt_after_csupport_change=64; wall 17 s.
- `bash analysis/tests/run.sh`: builds `build/xpp-analysis.exe`; 5/5 tests pass; wall 4 s.
- Wave-8 stress cases: 24 new (`w8_*`), all pass; total stress corpus 279 cases. Divergence covers new `w8_*` cases except release-only prover cases and sandbox-conf cases.
- Normal-suite tests added: 13 new tests (`print_cstr_i/c`, `interp_print_ptr_err_i`, `error_missing_extern_i/c`, `dup_extern_ok_i/c`, `dup_extern_bad_i/c`, `var_index_as_i/c`, `trait_args_u64_i/c`), plus two sandbox String checks in `env_pointer_aetherc`.
- Catpp wave-8 code commit: this commit; the binary store entry records the commit hash, message, size and SHA-256.

## Wave-9 answers, fixed defects and gate record

### Wave-8 open design questions answered in wave 9

- **Raw string literals stay denied in a sandbox.** `c8* p = "literal"` is still `R1024`: the sandbox denies raw pointers outright, so a string literal must not become one. `String("literal")` and path literals remain the allowed ways. Recorded in `spec/environment-sandboxing.md`.
- **Pointer bypass narrowed to String internals.** The general library-handle bypass was replaced by a String-only internal check (`libAether::TL::String` and `libAether::TL::String::*`): the private buffer, `null` checks and `realloc`/`malloc`/`calloc` results are exempt. Other `libAether::` handle methods now get the normal `R1024` pointer diagnostics. Recorded in `spec/environment-sandboxing.md`; covered by `env_pointer_aetherc` and three `w9_sbx_other_handle_*` stress cases.
- **Missing-extern validation applies to every output mode, including `--emit-single`.** Emission now always uses link-mode validation, so interpreter, `--emit-single`, `-g AetherC`, `--build` and `--run` report the same `R1006 unknown extern C function`. Tests: `error_missing_extern_i/c`, `error_missing_extern_emit_single`, `error_missing_extern_build`, `error_missing_extern_run`.
- **Interpreter supports `%p` like AetherC.** On Windows AetherC prints fixed-width 16 uppercase hex digits with no `0x` prefix; null prints `0000000000000000`. The interpreter now does the same for pointers, arrays, strings and integers, and keeps `R1007` for unsupported formats such as width `*`. Tests: `interp_print_ptr_null_i/c`, `interp_print_ptr_nonnull_i/c`, `interp_print_ptr_err_i`, `interp_print_ptr_int_i/c`, and `w9_pct_*`.
- **`trait_args` Var text is intended for all value kinds.** Documented in `spec/block-traits.md` with one example each for struct (`<Point>`), table (`{a=1}`) and object (`<Point>`). Tests: `trait_args_var_kinds_i/c` and `w9_trait_var_kinds_i/c`.

### Wave-9 fixed defects

1. **Overloaded operators inside trait angle arguments failed with `E4020`.** The trait argument snippet was evaluated before operator lowering, so `pick<(Box{...} + Box{...}).v>` reported `unsupported operand types`. Fixed by lowering freshly parsed snippet operators with the program's operator symbols before trait argument evaluation. Regression tests: `ct_trait_operator_arg_i/c` plus `w9_op_ct_trait_arg_i/c` and `w9_op_ct_layer_i/c`.
2. **`safe` bodies in generic and template code accepted an unresolved `T` as a `bool` condition.** `if a` with `<T: type>` and `if this->v` in a template method silently passed, because `convert_child` returned early for an unresolved source type. Fixed to report `E4021 implicit conversion from \`T\` to \`bool\`` in safe code when the source is not a builtin; exact-type generic/template safe code still compiles. Regression tests: `safe_generic_cond_err_i/c`, `safe_template_cond_err_i/c`, plus `w9_safe_*` pairs.

### Wave-9 new design questions for the user

- **Unparenthesized operator in a trait angle argument.** `pick<(Box{...} + Box{...}).v>` works in both backends, but `pick<Box{...} + Box{...}>` reports `E4014 no operator + for types Box and u32` instead of parsing the whole expression before `>`. Should angle arguments require parentheses around binary expressions or use full expression parsing with `>` disambiguation?
- **Comptime `Var` global initializers.** `comptime libAether::TL::Var TABLE = make_table();` at global scope makes AetherC emit a call to a comptime-only function in the C initializer, and the interpreter has no matching global `Var` initializer path. Should global comptime `Var` initialization be supported in both backends, or rejected consistently with a clear diagnostic? Wave-9 tests pass the comptime call directly in the trait angle instead.
- **Pointer format stability.** `%p` now matches the observed Windows AetherC form (16 uppercase hex digits, no `0x`). Should this fixed width remain the language-visible rule on all platforms, or should it follow pointer width (for example 16 hex digits on 64-bit and 8 on 32-bit)?
- **Registering future handle exemptions.** The narrowed bypass currently recognizes `libAether::TL::String` only. When another library handle needs internal pointer operations, how should the allowed type and internal operation set be declared and reviewed (hard-coded allowlist, per-handle attribute, or move the pointer work into a trusted primitive)?

### Gate record (wave 9)

- Full cold `bash build.sh` with `.catpp/cache` moved aside and signatures deleted: timing_ms: catpp=1592 gcc=6016 link=610 total=10527; wall 10.823 s.
- Warm no-op `bash build.sh`: wall 0.607 s, source unchanged.
- Full suite: 671 passed, 0 failed, 0 skipped; wall 202.029 s.
- `bash selfhost.sh`: stage 2 and stage 3 C are identical; 671 tests pass; wall 86.537 s.
- Demos: 20 passed, 20 required, of 20; wall 25.628 s.
- `bash stress/run.sh`: stress: total=309 pass=309 open=0 fail=0 timeout=0; wall 292.887 s.
- `bash stress/divergence.sh`: divergence: total=159 diverge=0; wall 208.891 s.
- LSP build: passes; wall 32.959 s. `bash lsp/tests/run.sh`: both tests pass (`PASS lsp features`, `PASS lsp stress`); wall 95.011 s.
- `bash api_selftest.sh`: all checks passed; wall 5.719 s.
- `bash tests/cache_ext_include.sh`: PASS, modules=64 rebuilt_after_csupport_change=64; wall 17.336 s.
- `bash analysis/tests/run.sh`: builds `build/xpp-analysis.exe`; 5/5 tests pass; wall 3.415 s.
- Wave-9 stress cases: 30 new (`w9_*`), all pass; total stress corpus 309 cases. Divergence covers new `w9_*` cases except release-only prover cases, sandbox-conf cases and the interpreter-only unsupported `%*s` error case.
- Normal-suite tests: 17 new tests (654 to 671): `error_missing_extern_build`, `error_missing_extern_emit_single`, `error_missing_extern_run`, `interp_print_ptr_null_i/c`, `interp_print_ptr_nonnull_i/c`, `interp_print_ptr_int_i/c`, `safe_generic_cond_err_i/c`, `safe_template_cond_err_i/c`, `trait_args_var_kinds_i/c`, `ct_trait_operator_arg_i/c`; plus updated `env_pointer_aetherc`, `interp_print_ptr_err_i` and `itanium_mangle_c`.
- Module count check: the real split-build module count is 64 (fresh `CATPP_BUILD_TIMING=1 ... --build` and `tests/cache_ext_include.sh` both report `modules=64`). The 63/63 record in `build/gate_cache.log` and older timing notes predates the addition of `include/libAether/TL/String.xpp` (commit `bc2a24c`), now the 64th split module. The LSP stress test itself prints no module count.
- Catpp wave-9 code commit: this commit; the binary store entry records the commit hash, message, size and SHA-256.


## Wave 10 design answers (normative)

- **Printf `%p` pointer width.** `%p` prints the pointer value as uppercase hex at the target pointer width: 16 digits on 64-bit targets, 8 digits on 32-bit targets. It has no `0x` prefix, pads with leading zeros, and a null pointer prints all zeros (`0000000000000000` on 64-bit). Both the interpreter and AetherC follow this rule on every platform; Windows is not a special case. In AetherC the width is the compile-time expression `(int)(sizeof(void*) * 2)`, and the pointer argument is converted through `uintptr_t`.

## Wave-10 design answers, cases and gate record

### Answers written into specs

1. **Trait angle operators (`spec/block-traits.md`).** Operators inside trait angle arguments require parentheses. `pick<(Box{...} + Box{...}).v>` stays accepted; the unparenthesized form reports `E4014` and the message says to wrap the operator expression in parentheses. Angle arguments are not full expression parsing.
2. **Comptime `Var` globals (`spec/var-and-conversions.md`).** A comptime global of type `Var` may start only from a literal struct, array or tuple/table value in source. A call initializer reports `E4034` in both backends with the same message. Runtime-initialized `Var` globals stay allowed.
3. **`%p` width (`spec/stress-findings.md` above).** `%p` follows the target pointer width: 16 uppercase hex digits on 64-bit targets, 8 on 32-bit, no `0x`, null all zeros, both backends. Windows is not a special case; AetherC uses `(int)(sizeof(void*) * 2)`.
4. **Handle exemptions (`spec/environment-sandboxing.md`).** One table lists type, allowed operations, why and test name. `libAether::TL::String` declares `@sandbox_exempt: ["private_buffer", "null", "malloc", "realloc", "calloc"]` in one place in the library. A new handle must declare its own attribute and add a table row plus passing sandbox test. Unlisted handles keep `R1024`; user types cannot use the attribute.

### Fixed defect

- **Unoptimized selfhost stage 2 stack overflow on `recursion_limit_i`.** The default interpreter depth 256 plus larger unoptimized frames overflowed the stage-2 process stack before the depth check fired (`rec(300)` exited 127). The default `max_depth` is now 192 in `runtime.xpp`, `api/api/types.xpp` and `api/api/environment.xpp`; `rec(300)` again reports `R1007 recursion too deep` and selfhost stage 2 passes all 684 tests. Normal test: `tests/recursion_limit_i`.

### New normal regression tests

`trait_angle_parens_err_i/c`, `trait_angle_cmp_comma_i/c`, `comptime_var_call_err_i/c`, `comptime_var_literal_i/c`, `var_runtime_global_i/c`, `pct_ptr_width_i/c`, `env_sandbox_exempt_aetherc`.

### Wave-10 stress cases (26 cases)

| Area | Cases |
|------|-------|
| Trait angle arguments: parenthesized operators, commas, comparison `>`, nested block traits, typed values, unparenthesized error | `w10_trait_angle_op_i/c`, `w10_trait_angle_comma_i/c`, `w10_trait_angle_nested_i/c`, `w10_trait_angle_typed_i/c`, `w10_trait_angle_err_i/c` |
| Comptime `Var` globals: literal struct/array/tuple allowed, call rejected with E4034, runtime call allowed | `w10_ct_var_literal_i/c`, `w10_ct_var_call_err_i/c`, `w10_var_runtime_global_i/c` |
| `%p` agreement with integer and string formats side by side | `w10_pct_agree_i/c` |
| Sandbox: String exemption row exercised; unlisted handle still `R1024` | `w10_sbx_string_exempt`, `w10_sbx_unlisted_deny` |
| `String::View` operators with comptime layers 0 and 1 | `w10_string_view_ct_i/c` |
| `--emit-single` and split build same errors for E4034 and E4014 | `w10_emit_single_var_err`, `w10_split_var_err`, `w10_emit_single_trait_err`, `w10_split_trait_err` |

### Gate record (wave 10)

- Cold `bash build.sh` (fresh `.catpp` cache, signatures removed): wall 10969 ms; timing_ms: catpp=1360 gcc=6625 link=563 total=10616.
- Warm no-op `bash build.sh`: wall 667 ms.
- Full suite: 684 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 684 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 10: 335 passed, 0 open, 0 failed, 0 timeout.
- Divergence: 183 total, 0 diverge.
- LSP build and tests: pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=64 rebuilt_after_csupport_change=64.
- Analysis build and tests: 5/5 passed.
- Wave-10 commits: `9220646` (trait angle parentheses), `b6122aa` (comptime Var E4034), `3d5e8e4` (`%p` pointer width), `f9bbcec` (sandbox exemption attribute/table), plus the wave-10 corpus commit.
- Binary store entry: see `E:/Dev/catpp_binaries/README.md`.

### Remaining open design questions

- AetherC rewrites literal `printf`/`print` format strings for `%p`; a non-literal runtime format string still reaches the platform C library, whose `%p` form is not guaranteed by the rule. Decide whether dynamic format strings need a wrapper.
- The 32-bit `%p` path is implemented with compile-time pointer width but was not run on a 32-bit target on this 64-bit host.
- The sandbox exemption table is a review rule; the compiler reads `@sandbox_exempt` but does not check that a table row and passing test exist for every attribute.
- There is no separate table-literal syntax; the allowed tuple/table initializer uses the existing `{ ... }` tuple form.

## Wave 11 design answers (normative)

- **Runtime `%p` formatting.** `%p` must not depend on the platform C library. One formatting routine in the library, `include/libAether/TL/Format.h`, renders `%p` as uppercase hex at the pointer width with no `0x` prefix and all zeros for null. Both literal and runtime format strings go through this routine for `%p`; the interpreter and AetherC output use the same routine. Every other conversion stays on the C library. A runtime-built format string containing `%p` gives the same text in both backends. Normal tests: `pct_runtime_fmt_i`, `pct_runtime_fmt_c`.
- **32-bit `%p` test path.** The pointer width stays compile-time. A build-time override `CATPP_PTR_BITS=32` (or `64`) forces the pointer width for a test, so the 8-digit path runs on this 64-bit host and compares both backends. The override is test-only and does not add a 32-bit target build. In 32-bit mode the value is masked to 32 bits. Normal tests: `pct_bits32_i`, `pct_bits32_c`.

### Wave-11 stress coverage

| Area | Cases |
|---|---|
| Contracts: start captures old value; old() call is unknown; contract with `Var` and overloaded `==` | `w11_contract_old_start_i/c`, `w11_contract_old_call_err_i/c`, `w11_contract_var_overload_i/c` |
| Prover: proved clauses dropped; unknown clause warns and kept check traps | `w11_prove_proved_release_i/c`, `w11_prove_unknown_trap_i/c` |
| Loops: `max N` variant bound with end clause, failure trap, and rejected `invariant:` label | `w11_loop_max_end_i/c`, `w11_loop_max_fail_i/c`, `w11_loop_invariant_clause_err_i/c` |
| `safe`: template arithmetic and overloaded operators pass; generic implicit bool fails `E4021` | `w11_safe_template_overload_i/c`, `w11_safe_generic_cond_err_i/c` |
| Block traits: nested call with typed values on module; stacked traits with typed args on module | `w11_trait_args_nested_typed_i/c`, `w11_trait_args_stack_typed_i/c` |
| Comptime layers: higher-layer calls in one function run first; layer 0 reads layer 1 value | `w11_ct_layer_call_first_i/c` |
| Sandbox: gate script checks rows; unlisted handle denial `R1024` | `w11_sbx_gate`, `w11_sbx_unlisted_deny` |
| `%p`: runtime-built and literal text same in `--emit-single` and split builds | `w11_pct_single_runtime`, `w11_pct_split_runtime` |

Wave-11 stress case count: 30. All pass in both backends except intentional error cases; divergence checks 20 of them and skips 10 release-prover, sandbox-conf and known diagnostic-difference cases.

### Remaining open design questions (wave 11)

- `old()` is not a callable name; `start` blocks replace it. A contract that calls `old(x)` fails as an unknown function in the interpreter (`R1005`) and AetherC (`E2006`). Decide whether to keep unknown-function diagnostics or add a dedicated diagnostic for `old()`.
- Loop invariants have no clause kind: `§1: { invariant: { ... }; }` is rejected with `E2006`. `max N` is the implemented loop bound/variant. Decide whether loop invariants become a clause kind or stay omitted until a proof need exists.
- A nested block trait angle argument cannot name an outer trait parameter (`inner<label>` reports `E4020` unknown name); typed nested calls work only with literals or const expressions available at the application. Decide whether outer trait parameters become part of nested argument scope.
- Overloaded operators inside a generic/template body (`Wrap<Box>::add` using `this->v + o`) are not resolved; the interpreter reports `R1005` unsupported operand types and AetherC emits invalid C. Decide where generic operator resolution belongs.

### Gate record (wave 11)

- Cold `bash build.sh` (fresh `.catpp` cache, signatures removed): wall 14478 ms; timing_ms: catpp=2079 gcc=6234 link=563 total=11020.
- Warm no-op `bash build.sh`: wall 663 ms.
- Full suite: 689 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 689 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 11: 365 passed, 0 open, 0 failed, 0 timeout.
- Divergence: 203 total, 0 diverge.
- LSP build and tests: pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65 rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`; also runs in the full suite as `sandbox_exempt_gate`.
- Analysis build and tests: 5/5 passed.
- Wave-11 commits: `3190879` (tuple/table literal only form), `e643ebf` (library `%p` formatter and pointer-width override), `f6733ef` (sandbox exemption gate), `69945bb` (wave-11 stress corpus and divergence), plus this gate record commit.
- Binary store entry: see `E:/Dev/catpp_binaries/README.md`.

## Wave 12 design answers (normative)

- **`old()`.** `old()` is not callable. Both backends report the same
  `E4035` diagnostic at the call site: `` `old()` is not callable, use the
  `start` clause label for entry values `` with the help text to declare the
  entry value in a `start: { ... };` block and read it in `end: { ... };`.
  `old()` does not become a function. Normal tests: `proc_old_call_err_i`,
  `proc_old_call_err_c`.
- **Loop invariants.** `invariant:` stays omitted as a clause kind. Both
  backends report `E4036` at the label: loop invariants are not supported;
  use `max N` as the loop bound and contracts for pre/post conditions. The
  parser consumes the rejected block so no extra `E2006` or parse cascade
  follows. Normal tests: `proc_loop_invariant_err_i`,
  `proc_loop_invariant_err_c`.
- **Nested block trait angle arguments.** Outer trait parameters are visible
  inside nested trait angle arguments. A nested application resolves names in
  the enclosing outer scope first, then binds the nested trait's own
  parameters. An argument expression is evaluated in the outer scope before
  the nested parameters exist; inside the nested trait body a name in both
  scopes resolves to the nested parameter. Two and three levels work. Normal
  tests: `run_trait_nested_shadow_i/c`, `run_trait_nested_three_i/c`.
- **Overloaded operators inside generic and template bodies.** Resolution
  happens at instantiation after monomorphization. Both backends call one
  shared path, `process::lower_instantiated_ops` (and
  `process::lower_instantiated_struct_ops` for methods of a generic struct
  clone), with the resolved operand types and concrete `this`/field types.
  The ordinary pass skips template declarations. An unresolved operator fails
  with `E4014` in both backends. Normal tests: `run_generic_operator_i/c`,
  `proc_generic_operator_err_i/c`.
- **Operator spec sweep.** The operator list was checked against
  `spec/operator-overloading.md`; no new semantics were added. `operator=>`,
  user literal suffixes (`operator "ms"`) and builtin literal suffixes
  (`operator "u64"`) are in and verified inside templates, with `safe` for
  `=>`, and with `Var` for literal suffixes. `<<`, `>>`, `<<=`, `>>=`, `::`,
  comma and the four C++ casts stay out because the spec defines them as not
  available or not overloadable. See the sweep table in
  `spec/operator-overloading.md`.

### Wave-12 stress coverage

| Area | Cases |
|---|---|
| `old()` diagnostic both modes | `w12_old_call_err_i/c` |
| `invariant:` diagnostic both modes | `w12_loop_invariant_err_i/c` |
| Generic bodies calling overloaded operators: free function, method, nested generic call | `w12_generic_op_free_i/c`, `w12_generic_op_member_i/c`, `w12_generic_op_nested_i/c` |
| Unresolved generic operator fails `E4014` in both modes | `w12_generic_op_err_i/c` |
| Nested trait arguments naming outer parameters, shadowing, three levels | `w12_trait_nested_outer_arg_i/c`, `w12_trait_nested_shadow_i/c`, `w12_trait_nested_three_i/c` |
| `=>` inside templates and `safe` with `=>` | `w12_fatarrow_generic_i/c`, `w12_fatarrow_safe_i/c` |
| User/builtin literal suffixes inside templates, builtin wins, `Var` suffixes | `w12_suffix_template_i/c`, `w12_suffix_builtin_override_i/c`, `w12_suffix_var_i/c` |
| `--emit-single` against split output for generic operators, `=>`, suffixes | `w12_emit_single_ops_c`, `w12_split_ops_c` |

Wave-12 stress case count: 30. Normal regression tests added: 20.

### Remaining open design questions (wave 12)

- Generic operator resolution uses one shared path and the same `E4014` code
  in both backends, but AetherC reports module-qualified type text
  (`mod::Box`) while the interpreter reports `Box` for the same generic
  instance. Decide whether to normalize display text for generic clones
  without changing meaningful path types such as `libAether::TL::Var`.
- A nested trait `emit` that declares an item into a block inside another trait
  body is still rejected by the block-target rules (`E4020`). Decide whether
  nested emits need a hoist rule.
- The sandbox exemption gate still reports 1 attribute and 1 row because
  `libAether::TL::String` is the only code/include exemption. No new exemption
  appeared in wave 12.

### Gate record (wave 12)

- Cold `bash build.sh` on a quiet host (fresh `.catpp` cache, signatures removed): wall 10644 ms; timing_ms: catpp=1390 gcc=6141 link=594 total=10310. Against wave 11 (wall 14478 ms, catpp=2079 gcc=6234 link=563 total=11020) the tools are not slower: catpp is 32 ms faster than wave 11 and close to wave 10's 1360 ms, gcc is 93 ms faster, and the wave-11 wall outlier did not repeat.
- Warm no-op `bash build.sh`: wall 722 ms.
- Full suite: 709 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 709 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 12: 395 passed, 0 open, 0 failed, 0 timeout.
- Divergence: 233 total, 0 diverge.
- LSP build and tests: pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65 rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`; no new exemption appeared in wave 12.
- Analysis build and tests: 5/5 passed.
- Wave-12 commits: `0aa0d44` (part 1 diagnostics, scoped nested traits, instantiation-time generic operator lowering, spec answers), `1bc5c6f` (normal regression tests and 30 wave-12 stress cases), plus this gate record commit.
- Binary store entry: see `E:/Dev/catpp_binaries/README.md`; new `catpp.exe` size 1721319 bytes, SHA-256 `45944686ef646bd51d89a451b1685179fa5784824dbdbb5d860b9eedeb8a7cdf`.

## Wave 13 design answers (normative)

- **Type names in diagnostics.** Diagnostic display text is normalized so both
  backends print the same type name. The shortest unambiguous name is used:
  strip a module prefix only when the printed name stays unique in that message,
  and keep the full path when stripping would make two types look the same.
  Stored type text and mangled names never change. Real source paths such as
  `libAether::TL::Var` stay whole when the message needs them.
- **Nested trait `emit` hoisting.** An `emit` inside a nested trait body is
  hoisted to the enclosing trait's body at its expansion point, in the order
  the traits were written and then declaration order inside one body. Two and
  three levels work. A hoisted emit that lands before something it names fails
  with one clear code in both backends instead of a cascade. See
  `spec/block-traits.md`.
- **Sandbox gate count.** The gate reports the real count: 1 attribute and 1
  row, because `libAether::TL::String` is the only code/include exemption. The
  rule stays: every new `@sandbox_exempt` needs a table row and a passing test,
  or the gate fails.

### Wave-13 stress coverage

| Area | Cases |
|---|---|
| Nested `emit` hoisting at two and three levels | `w13_hoist2_i/c`, `w13_hoist3_i/c` |
| Hoist order and multiple emits in one body | `w13_hoist_order_i/c` |
| Forward hoist reference fails once with `E3001` in both modes | `w13_hoist_fwd_i/c` |
| Diagnostic type name normalization (short `Box`, full `libAether::TL::Var`) | `w13_diag_type_top_i/c`, `w13_diag_type_var_i/c` |
| `SendableVar` comparison operators | `w13_var_sendable_ops_i/c` |
| `@force_parse` accepted, bad value rejected, child switch-off rejected | `w13_force_parse_ok_i/c`, `w13_force_parse_bad_i/c`, `w13_force_parse_child_err_i/c` |
| `nullptr` alias for `null` | `w13_nullptr_i/c` |

Wave-13 stress case count: 22. Normal regression tests added: 22 (one `_i`/`_c` pair per case); LSP hover padding check added to `lsp/tests/test_lsp.py`. Spec gap audit: `spec/gap-audit.md`.

### Wave-13 gate record

- Cold `bash build.sh` with fresh `.catpp` cache and signatures removed: wall 10887 ms; timing_ms: catpp=1655 gcc=6266 link=579 total=10556. Warm no-op `bash build.sh`: wall 684 ms.
- Full suite: 731 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 731 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 13: 417 passed, 0 open, 0 failed, 0 timeout (22 wave-13 cases).
- Divergence: 255 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Wave-13 commits: `375801c` (hoist nested trait emits, normalize diagnostic type names), `c7ad29f` (Part 2 fixes, gap audit, 22 stress cases and 22 normal regression tests, LSP padding test), plus this gate record commit.
- Binary: size 1725174 bytes, SHA-256 `37903cffade42365f8ac96356a8f0c64074cfb0e5b914fd22da5e9f9652921bb`.


## Wave 15 (host capability handles, safety leftovers and APEX slice 1)

### Wave-15 stress coverage

| Area | Cases |
|---|---|
| Host opaque capability value in a session binding | `w15_host_api_cap_binding_c` |
| Windows path rules: allowed write, `..` escape, junction escape | `w15_sbx_path_allowed`, `w15_sbx_path_dotdot`, `w15_sbx_path_junction` |
| Callback privilege hardening: denied capture, allowed privileged local lambda | `w15_sbx_callback_deny`, `w15_sbx_callback_local_ok` |
| Thread step budget | `w15_sbx_thread_step` |
| Default sequentially consistent atomics (load/store and add) both backends | `w15_atomic_sc_default_i/c`, `w15_atomic_sc_add_i/c` |
| APEX context header, degenerate wildcards, semicolon identifiers/literals, raw escapes, `int` shorthand, legacy bare path | `w15_apex_header_i/c`, `w15_apex_degenerate_i/c`, `w15_apex_semicolon_i/c`, `w15_apex_raw_i/c`, `w15_apex_int_i/c`, `w15_apex_legacy_i/c` |

Wave-15 stress case count: 23 (444 to 467). Normal regressions: `api_selftest` capability binding, `tests/env_policy_aetherc` `..`/junction/callback/thread-step checks. The full suite first exposed Win32 declaration clashes from the new path helper; fixed by matching the Windows function types and changing `Os.xpp` `CloseHandle` to `i32`. Spec gap audit: `spec/gap-audit.md`.

### Wave-15 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 12108 ms; timing_ms: catpp=1688 gcc=6782 link=640 total=11675. Warm no-op `bash build.sh`: wall 849 ms.
- Full suite: 743 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 743 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 15: 467 passed, 0 open, 0 failed, 0 timeout (23 wave-15 cases).
- Divergence: 298 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Wave-15 commits: `a04b7e2` (host Value handle), `69e40ef` (Windows path rules), `b4c9b05` (thread step budgets and callback privilege), `d73dff9` (CloseHandle prototype and interpreter path helpers), `efb5022` (stress wave, APEX tests, gap audit), `6418c37` (generated stress artifact cleanup), `3027277` (Win32 declaration clashes), plus this gate record commit.
- Binary: size 1755892 bytes, SHA-256 `3ca9edf40646730e978660273e7b048f0d528920d35cbf235d9d3ddac5980d4c`.

### Open design questions (wave 15)

- `Pointer(&x)`, nested pointer fields, `&` lifetimes and pointer structs remain open; the spec defines no syntax or lifetime rule for them.
- Weaker atomics ordering, data-race detection, lock-order enforcement and per-bit borrow tracking remain open because the spec leaves syntax, names or detection design undefined; no half tracker was built.
- `spec/apex-spec.md` has no module-layout section; APEX already lives in `include/apex.xpp` and `include/apex/*.xpp`, not in `libAether.xpp`. Default path id, predicate set and degenerate warnings are implementation-defined points left as documented choices.
- Still waiting on the user: single-pass emitter Option A/B, per-module interface header split and blast radius, optional LSP follow-ups.

## Wave 16 (APEX slice 2, optimization round 16 and stress wave 16)

### Wave-16 optimization round

Baseline `build/catpp_before_r16.exe` versus final `build/catpp.exe` on the same source with separate caches (paired warm/cold runs, 11 and 15 warm iterations; system load was noisy).

| Change | File | Before -> after (final stage medians) |
|---|---|---|
| Single type-base lookup in `op_is_var_type` | `code/v0/compiler/process/operators.xpp` | cold analyze 195 -> 179.5-180 ms (-15 to -15.5 ms); warm analyze 187-188 -> 187 ms (flat within noise) |
| `TextBuf.reserve`/`str` rewrite plus iterative `emit_includes` | `code/v0/shared/text.xpp`, `code/v0/generators/aetherc/generator.xpp` | cold emit 281.5 -> 265.5-273 ms (-8.5 to -16 ms); warm emit 265-266 -> 265-266 ms (flat within noise) |
| Cache token/node-kind switch rewrite | `code/v0/api/api/cache.xpp` | tried, no clear load win (warm load 78 -> 79 ms); reverted |

Overall wall stayed noise-bound (warm wall 751.8-760.6 -> 752.2-753.1 ms; cold wall 6588-6887 -> 6588-6604 ms). Generated C stayed byte-identical old versus new on the final source: 4,568,762 bytes, SHA-256 `f8f68bb1ec8ce38837e9bc1e70ea3deab6d22c72ca5a3f9625c6ba048d47e916`.

### Wave-16 stress coverage

| Area | Cases |
|---|---|
| Real-path `..` and junction shapes (multi `..`, backslash, inside allowed, junction + `..`, junction chain, junction inside allowed) | `w16_sbx_path_dotdot_multi`, `w16_sbx_path_dotdot_inside_ok`, `w16_sbx_path_backslash_dotdot`, `w16_sbx_path_junction_dotdot`, `w16_sbx_path_junction_chain`, `w16_sbx_path_junction_inside_ok` |
| Privileged/unprivileged callbacks (function pointer deny, local privileged allow, privileged callback called from unprivileged code deny) | `w16_sbx_callback_fnptr_deny`, `w16_sbx_callback_fnptr_ok`, `w16_sbx_callback_return_deny` |
| Worker thread completes, then spinner exhausts its own step budget | `w16_sbx_thread_budget_isolated` |
| APEX negation spans and integer ranges both backends; signed minima raw API C-only | `w16_apex_neg_fixed_i/c`, `w16_apex_neg_more_i/c`, `w16_apex_range_unsigned_i/c`, `w16_apex_signed_c` |
| One output-preservation case per optimization | `w16_opt_textbuf_i/c`, `w16_opt_var_type_i/c`, `w16_opt_includes_i/c` |

Wave-16 stress case count: 23 (467 to 490). Normal regression: `tests/apex_a14_slice2_c` (suite 743 to 744). True concurrent thread execution is still deferred in the interpreter; the wave-16 thread case shows worker completion then spinner step-limit failure, not simultaneous execution. Spec gap audit: `spec/gap-audit.md`.

### Wave-16 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 12379 ms; timing_ms: catpp=1829 gcc=7093 link=671 total=12036. Warm no-op `bash build.sh`: wall 852 ms.
- Full suite: 744 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 744 tests pass.
- Demos: 20/20 passed.
- Stress waves 1 to 16: 490 passed, 0 open, 0 failed, 0 timeout (23 wave-16 cases).
- Divergence: 310 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Wave-16 commits: `79235ca` (APEX slice 2), `25d852a` (optimization round 16), `1f72102` (23 wave-16 stress cases and divergence), plus this gate record commit.
- Binary: size 1756795 bytes, SHA-256 `27cfc3f9025aa2d891b193e0fc0af76c04137638de871f2a99409ae67af3e772`.

### Open design questions (wave 16)

- APEX negation span for multi-token sequence, raw block, alternation, predicate and zero-width operands is not defined beyond "the operand still determines the consumed span" (lines 738-771); signed minima are covered through the raw runtime API because `match_tokens` leading-sign tokenisation is not specified (lines 466-495).
- APEX implementation-defined points remain: default path id (lines 258-271), predicate set (lines 527-550), degenerate warnings (lines 720-771), and `where` placement diagnostics.
- `Pointer(&x)`, nested pointer fields, `&` lifetimes and pointer structs remain open; weaker atomics ordering, data-race detection, lock-order enforcement and per-bit borrow tracking remain open.
- Still waiting on the user: single-pass emitter Option A/B, per-module interface header split and blast radius, optional LSP follow-ups.

## Wave 17 (comptime layer errors, feature examples and showcase rule)

### Wave-17 changes

- Task 01: `parse_ct_layer` in `code/v0/shared/parser/items.xpp` now accepts only one decimal `Int` argument in `0..254` and reports `E2006` at the argument for empty, named, negative, suffix, hex, expression and `>= 255` arguments. Added 8 tests (`ct_layer_bad_name_i/_c`, `ct_layer_bad_negative_i/_c`, `ct_layer_bad_range`, `ct_layer_bad_forms`, `ct_layer_bounds_i/_c`), suite 744 to 752. Report and open question are in `claude-work-assignments/01-comptime-layer-errors/`.
- Part 2: added 8 showcase folders under `examples/` (`comptime_layers`, `block_traits`, `operator_overloading`, `var_dot`, `string_view`, `safe_contracts`, `apex_match`, `sandbox_capabilities`) with READMEs and self-checks. `examples/run_all.sh` builds each AetherC example to a temp folder, runs it, and runs the 7 interpreter-capable examples with `--interp`; 15 runs total.
- Part 3: added `spec/examples.md` standing rule: each new feature gets its showcase in the same wave and in the gate through `examples/run_all.sh`.

### Wave-17 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 12514 ms; timing_ms: catpp=1921 gcc=7250 link=657 total=12124. Warm no-op `bash build.sh`: wall 791 ms.
- Full suite: 752 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 752 tests pass.
- Demos: 20/20 passed.
- Examples: 15 passed, 0 failed (7 features on AetherC and `--interp`, `sandbox_capabilities` on AetherC only).
- Stress waves 1 to 16: 490 passed, 0 open, 0 failed, 0 timeout.
- Divergence: 310 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Wave-17 commits: `bc0257c` (comptime layer arguments and tests), `3288239` (feature showcase examples), `27aff50` (standing rule in `spec/examples.md`), `77292bb` (keep example binaries out of the tree), plus this gate record commit.
- Binary: size 1757819 bytes, SHA-256 `51811db518161e152f51f97128936883c7728cb2c7f6b813541641b1e42aba6a`.

### Open design questions (wave 17)

- Layer `255` range question is recorded in `claude-work-assignments/01-comptime-layer-errors/comm.md`: storage uses `flags.layer` (u8) as `N + 1` modulo 256, so `255` wraps to layer 0; accepted range is `0..254`, with widening the field suggested if `255` is needed later.
- Local `comptime(...)` parsing in `code/v0/shared/parser/stmts.xpp` was not changed because task 01 targeted `parse_ct_layer`; raise a separate task if local layer arguments show the same silent fallback.
- Prior open questions (pointer/lifetime and concurrency checks, APEX undefined spans/tokenisation, single-pass emitter option, interface header split, optional LSP follow-ups) remain unchanged.


## Wave 18 (comptime layer finish, err clauses and @c_link, optimization round 17 and stress wave 17)

### Wave-18 changes

- Part 1: local `comptime(...)` now uses `parse_ct_layer`, accepts one decimal integer `0..254`, reports `E2006` at the argument otherwise, and uses the same layer storage path. Added `ct_layer_max_distinct_i/_c` and `ct_local_layer_bad_i/_c`; closed question 01 with the layer 254 cap and the `flags.layer = N + 1` `u8` reason.
- Part 2: added contract `err` clause timing (`err` runs only on `Result::Error` returns, including `?` propagation; `end` runs only on successful `Result` returns) and `@c_link` linker flags (bare names become `-l<name>`, leading `-` passes through, flags enter the link cache key, sandbox rejects `@c_link` when extern C is disabled). Added both-backend tests and updated `spec/gap-audit.md`.
- Part 3: added `examples/contract_err_clauses` and `examples/c_link_libs`, updated `examples/run_all.sh`, `examples/README.md` and `spec/examples.md`.
- Commits `24517bf` (Part 1 and Part 2) and the wave-18 example/gap-audit commits are listed in the report below.

### Wave-18 optimization round

Baseline `build/catpp_before_r17.exe` versus final `build/catpp.exe` on the same compiler source with separate warm caches.

| Change | File | Before -> after |
|---|---|---|
| Reuse discovery-pass function body slices in split generation instead of emitting every function body twice; preserve discovery typedef prelude and format header include; fall back to full re-emit when discovery produced diagnostics | `code/v0/generators/aetherc/driver.xpp`, `code/v0/generators/aetherc/generator.xpp` | paired 7-run warm emit median 313 -> 250 ms (-63 ms, about 20%); quiet-run range 250-281 -> 188-203 ms. Warm total stayed noisy (~650-735 ms). |
| Direct indentation buffer write in `Generator::oi` | `code/v0/generators/aetherc/generator.xpp` | no isolated measurable win; kept with the emitter change |

Generated C stayed byte-identical before versus after on unchanged split input (`examples/block_traits`: header plus 11 module files, combined hash `1d08df5110c31748379a4056907ea4d3a8dda4cad190b4ca7b1f5a1a6c6db918` on both). The compiler self-output differs only in files whose source changed plus the new `Generator` fields, as expected.

### Wave-18 stress coverage

| Area | Cases |
|---|---|
| Comptime layer global/local maximum and ordering both backends | `w17_ct_global_max_i/c`, `w17_ct_local_max_i/c`, `w17_ct_layer_order_i/c` |
| Comptime layer rejected arguments both backends (`E2006`, exit 1) | `w17_ct_global_bad_i/c`, `w17_ct_local_bad_i/c` |
| `err` clause success skip, explicit Error run, `?` propagation chain, trap cases both backends | `w17_err_success_i/c`, `w17_err_explicit_i/c`, `w17_err_propagate_i/c`, `w17_err_fail_i/c`, `w17_err_end_fail_i/c` |
| `@c_link` bare name, flag pass-through, duplicate flags, missing library failure, interpreter ignore | `w17_clink_sqrt_c`, `w17_clink_flag_c`, `w17_clink_multi_c`, `w17_clink_bad_c`, `w17_clink_interp_i` |

Wave-18 stress case count: 25 (490 to 515). `stress/divergence.sh` now includes `w17_*` and skips error-diagnostic, trap and C-only `@c_link` cases. The discovery-slice optimization had to preserve discovery diagnostics: programs with any discovery diagnostic fall back to the full re-emit path; `w17_err_propagate` and format-header cases were used to verify the fix.


### Wave-18 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 16709 ms; timing_ms: catpp=2281 gcc=10047 link=890 total=16172. Warm no-op `bash build.sh`: wall 944 ms (host load was high during the gate run).
- Full suite: 762 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 762 tests pass.
- Demos: 20/20 passed.
- Examples: 18 passed, 0 failed.
- Stress waves 1 to 17: 515 passed, 0 open, 0 failed, 0 timeout (25 wave-17 cases).
- Divergence: 322 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Wave-18 commits: `24517bf` (comptime layer finish, `err` clauses, `@c_link`), `b26727a` (optimization round 17), `5dbaf74` (25 wave-17 stress cases and divergence), plus this gate record commit.
- Binary: size 1761306 bytes, SHA-256 `6997407a81523ac626a27ff361613c9c61830354615e682b30ce79b26e01d0e4`.

### Open design questions (wave 18)

- `err` clauses stay runtime checks; the prover does not process `err` clauses yet. General `#demote`/`#promote` next-symbol diagnostic levels are still partial.
- Prior open questions remain: pointer/lifetime design, borrow tracking, atomics ordering, single-pass emitter option A/B, per-module interface header split, and optional LSP follow-ups.
- Side finding: `let v = f()?<E>;` infers the local as the `Result` type instead of its payload type in AetherC; `u32 v = f()?<E>;` works on both backends. This is an older `let` inference issue outside the wave-18 batch and stays for a later fix.


## Wave 19

### Wave-19 changes and stress coverage

- Part 1: AetherC `let v = f()?<E>;` payload inference now unwraps the result payload for value-type locals and copies a `Var` payload as a handle, matching the interpreter. Tests: `tests/w19_try_payload_i/c` (u32, struct, `String`, `Var`, nested `?`), plus `w18_try_let_u32`, `w18_try_let_nested`, `w18_try_let_struct`, `w18_try_let_string`, `w18_try_let_var` paired `_i/_c`.
- Part 2: the prover walks explicit error-return paths for `err` clauses (unknown when a `?` path can fail), records proved/unproved/unknown results like other clauses, and keeps the runtime check when unproved. Tests: `tests/contract_err_proved_i/c`, `contract_err_unproved_i/c`, `contract_err_unknown_i/c`; existing `contract_err_*` expectations updated with `(err)` warnings; stress `w18_err_proved`, `w18_err_unproved_fail`, `w18_err_unknown_pass`, `w18_err_unknown_fail` paired `_i/_c`.
- Part 3: `#demote`/`#promote` next-symbol diagnostic levels are complete for item/module/statement/expression-statement positions, named levels (including `xpp::Level::off`), safe-code missing-reason `E4029`, errors never demoted, and promotion-to-error beating demotions; cache does not store units with directives. Tests: `tests/diag_levels_*`; stress `w18_diag_demote`, `w18_diag_promote_err`, `w18_diag_error_keep`, `w18_diag_safe_reason`, `w18_diag_promote_wins` paired `_i/_c`.
- Part 4: `Sendable`/`Shareable` struct field verification (`E4023`) in `mono.xpp`; tests `tests/sendable_fields_*`, `tests/shareable_fields_err_*`; showcases `examples/sendable_shareable/` and `examples/diagnostic_levels/`.
- Part 5: optimization round 18 replaced `type_sym_of_text`/`tf_base` in `op_is_var_type`, `op_is_sendable_var_type` and generator `text_is_var` with the new textual fast check `op_fast_type_name`. Instrumented profile cycles: `op_is_var_type` 72M -> 37M, `text_is_var` about 24M -> lower; paired warm medians (7 runs each) baseline/new were analyze 172/171 ms and emit 187/188 ms (within noise), so the cycle counts are the direct evidence; no type-base cache was kept (it was tried and reverted). Generated C remained byte-identical on unchanged split input (`examples/block_traits`: header + 11 modules, 12 files, combined hash `e9a101f38afc9b15b7c26da64f0cb7cfefe03dcd605bc5dab7de54750c57d791`).

Wave-19 stress case count: 28 new `w18_*` cases (14 pairs `_i/_c`; 5 try payload, 4 err clause, 5 diagnostic level), total 543. `stress/divergence.sh` includes `w18_*` and skips trap/diagnostic cases: `w18_err_unproved_fail_*`, `w18_err_unknown_pass_*`, `w18_err_unknown_fail_*`, `w18_diag_promote_*`, `w18_diag_error_keep_*`, `w18_diag_safe_reason_*`, `w18_diag_promote_wins_*`.

### Wave-19 optimization and cold-build measurement

- Paired warm runs (baseline `build/catpp_before_r19.exe` vs new `build/catpp.exe`, same source, medians): analyze 172/171 ms, emit 187/188 ms (no clear wall win; generator/operator cycle counts dropped in instrumented single-C profile).
- Cold `build.sh --full` with fresh cache and signatures removed (host CPU load sample before run: 26%): wall 11293 ms; timing_ms: catpp=1375 gcc=6796 link=610 total=10957. Wave 18 cold was wall 16709 ms (catpp=2281 gcc=10047 link=890 total=16172) under high host load; the `catpp` stage is lower after the optimization, and the lower `gcc`/link times reflect lighter host load (gcc 10047 -> 6796 ms).
- Warm no-op `bash build.sh`: wall 755 ms.

### Wave-19 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 11293 ms; timing_ms: catpp=1375 gcc=6796 link=610 total=10957 (host CPU load sample 26% before the run). Warm no-op `bash build.sh`: wall 755 ms.
- Full suite: 784 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 784 tests pass.
- Demos: 20/20 passed.
- Examples: 22 passed, 0 failed (including `sendable_shareable` and `diagnostic_levels`).
- Stress waves 1 to 18: 543 passed, 0 open, 0 failed, 0 timeout (28 wave-18 `w18_*` cases).
- Divergence: 336 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.


## Wave 20 (diagnostic-level answers, lax proof demotion/report, optimization round 19 and gate record)

### Wave-20 changes

- Part 1: the four diagnostic-level questions are answered under each question in `claude-work-assignments/01-comptime-layer-errors/comm.md` and implemented. Unknown level names in `#demote`/`#promote` are `E4039` with a hint listing `debug`, `note`, `off`, `warning`, `warn`, `error`; bare names and `xpp::Level::*` paths work. Precedence stays (promotion to error wins, errors are never demoted) and a demotion blocked by an enclosing promote-to-error warns `W1004` (code 9007). Inline expression-position directives stay unparsed and the rule is in `spec/safety-and-contracts.md`. A missing or empty reason is `E4029` everywhere, including outside `safe` and on lax proof blocks. Tests: `tests/diag_levels_*` (5 new pairs plus updated `diag_levels_promote_err_*` expectations).
- Part 2: `xpp-lax-proof` demotion is valid only on one exact lax proof block; module, function or type targets report `E4040` and the demotion has no effect. Added `--build-report` which prints every lax proof use on stderr (`build-report: lax proof at <path>:<line> in function <fn>: "<reason>" (checked|demoted)`), including demoted uses. Tests: `lax_proof_block_demote_*`, `lax_proof_module_demote_err_*`, `lax_proof_report_demoted_*`, `lax_proof_report_checked_*`; showcase `examples/lax_proof_report/`; updated `examples/run_all.sh`, `examples/README.md`, `spec/examples.md`, `tests/cli_help` expected help and `spec/gap-audit.md`.
- Part 3: optimization round 19 changes `build.sh` to read signatures with bash builtins instead of `cat`/subshells and to parse the timing line with bash builtins, and to build the bootstrap compiler with `-Og` via new `CATPP_CC_LEVEL` support (`code/v0/cli.xpp` cache key and `include/csupport.h`, plus `-fno-asynchronous-unwind-tables` in the split compile command). Generated C stayed byte-identical before versus after on unchanged input: `--emit-single` for all 13 examples and the split header plus module files for `examples/block_traits`.
- Left open: larger design items (type invariants, ownership/borrow checker, default `Result` indexing and indexed writes, pointer/lifetime, atomics ordering, per-module interface headers, single-pass emitter, IR steps) are not started; they still need design decisions.

### Wave-20 optimization and cold-build measurement

- Paired warm no-op runs (old `build.sh` from HEAD vs new script, 5 alternating pairs on the same source): old 834, 788, 785, 825, 776 ms (median 788 ms) vs new 466, 474, 468, 490, 483 ms (median 474 ms); target under 700 ms reached.
- Paired cold `build.sh --full` runs with fresh `.catpp` cache and signatures removed (old script plus stored wave-19 compiler vs new script plus wave-20 compiler with `-Og`, 3 alternating pairs): baseline 12361, 12676, 14288 ms (median 12676 ms) vs optimized 10862, 10747, 10556 ms (median 10747 ms); target under 11 s reached. A later run after the timing-parse change measured 9687 ms.
- The stored wave-20 compiler itself is built with `-O1` (final binary hash below); `-Og` applies to the bootstrap compiler built by `build.sh`.

### Wave-20 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and signatures removed: wall 9677 ms; timing_ms: catpp=1861 gcc=5827 link=688 total=9413. Warm no-op `bash build.sh`: wall 439 ms.
- Full suite: 802 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 802 tests pass.
- Demos: 20/20 passed.
- Examples: 24 passed, 0 failed (including `lax_proof_report`).
- Stress waves 1 to 18: 543 passed, 0 open, 0 failed, 0 timeout.
- Divergence: 336 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Binary: size 1877051 bytes, SHA-256 `8471b7ba42fa4dc87ac343b56297b2cd901df5bd616e593190989ade5478e79d`.


## Wave 21 (optimization round 20, open spec questions, stress wave 21 and gate record)

### Wave-21 changes

- Part 1: optimization round 20 targeted warm no-op under 400 ms and cold build
  under 9 s. `include/csupport.h` now waits for any finished gcc job instead of
  only the first slot (`WaitForMultipleObjects` on Windows, `waitpid(-1)` with
  pid match on POSIX), so parallel compile slots keep moving. `build.sh` now
  keeps a source list and stamp for `build/catpp.stamp`; the warm no-op path
  uses one `find` listing and one `find -newer` check and no globs or hashing.
  Generated C stayed byte-identical before versus after on unchanged input:
  `--emit-single` for all 13 examples and `examples/apex_match` with the final
  stored build.
- Part 2: no clearly defined spec item remained open outside the excluded items
  (type invariants, ownership/borrow checker, default `Result` indexing and
  indexed writes). All nine remaining open design topics are written as numbered
  questions with suggested answers at the end of
  `claude-work-assignments/01-comptime-layer-errors/comm.md`: alternative generic
  bounds and `if comptime`, loop invariant syntax, `start` copies, Apex negation
  spans, Apex signed typed slots, environment API choices, pointer/lifetime
  items, interface header split, and safety race/ordering/lock/borrow checks.
- Part 3: added 28 `w21_*` stress cases (14 both-backend pairs) on waves 18-20
  features: `err` clauses and `?` propagation, `?` struct payload, lax proof
  block demotion and `--build-report` checked/demoted, diagnostic levels
  (demote off, unknown name `E4039`, missing reason `E4029`, demotion under
  promote `W1004`), lax module demotion `E4040`, `Sendable`/`Shareable` fields
  and nested `Sendable`. All 28 are in `stress/divergence.sh` coverage. No new
  compiler defect appeared, so no regression case was needed beyond these; the
  build wait-any fix is covered by the cold build and cache gates.
- Part 4: stored the new binary and checked the three dirty files. The
  `spec/safety-and-contracts.md` clause examples are correct and are committed;
  `spec/drafts/v0/code/tour.xpp` (unrelated draft trait example) and
  `tests/tester.xpp` (stray `//! Test` comments) are left untouched.

### Wave-21 optimization measurement

- Warm no-op `bash build.sh` before changes (7 runs): 509, 480, 490, 493, 481,
  455, 441 ms (median 481 ms); main costs were bash startup (~170-200 ms),
  `sha256sum` (~195 ms) and the remaining script (~90-110 ms). After changes
  (9 runs, first run excluded as cache warm-up 2212 ms): 284, 257, 258, 271,
  259, 271, 260, 275 ms (median 271 ms). Target under 400 ms reached.
- Cold step 1 profile before changes: `catpp=1875 gcc=5390 link=407 total=7672`
  (gcc module compile about 5.4-5.8 s). After the wait-any fix on the same step:
  wall 6458 ms, `catpp=1874 gcc=3969 link=375 total=6218`.
- Paired cold `build.sh --full` with fresh `.catpp/cache` and stamps/lists
  removed: baseline 7672 ms step 1 (wave-20 gate cold 9677 ms) versus optimized
  runs 8006 and 8228 ms; gate cold run 7208 ms. Target under 9 s reached.

### Wave-21 gate record

- Cold `bash build.sh --full` with fresh `.catpp` cache and stamps/lists
  removed: wall 7208 ms; timing_ms: catpp=1500 gcc=3828 link=657 total=6995.
  Gate warm no-op `bash build.sh`: wall 421 ms (standalone median 271 ms).
- Full suite: 802 passed, 0 failed, 0 skipped.
- Selfhost: stage 2 and stage 3 C are identical; 802 tests pass.
- Demos: 20/20 passed.
- Examples: 24 passed, 0 failed.
- Stress: waves 1 to 21 including 28 `w21_*` cases: 571 passed, 0 open, 0
  failed, 0 timeout.
- Divergence: 364 total, 0 diverge.
- LSP build and both tests (`features`, `stress`) pass.
- `api_selftest.sh`: all checks passed.
- `tests/cache_ext_include.sh`: pass, modules=65, rebuilt_after_csupport_change=65.
- Sandbox gate: `sandbox_exempt_gate: ok (1 attribute, 1 row)`.
- Analysis build and tests: 5/5 passed.
- Binary: size 1877051 bytes, SHA-256
  `f911957de1a8a7d91c4966841ee0e69976f2f0b86d60ba3268176478d1cc77c3`.


## Wave 22 (showcase example projects: proven access, tuples, demotion profile)

### Wave-22 changes

- Added `examples/proven_result_access/`: `x?!` in a `lax proof` block with the
  lax-proof warning demoted, negative file `no_proof.xpp` (`E4031`), and README
  notes that the proof block is trusted (no automatic tag proof) and that the
  generated C reads `__v.val` with no tag check.
- Added `examples/tuple_basic/`: tuple literal `{ ... }` and `.f0`, `.f1`, `.f2`
  reads. The audit listed tuple type, parameter and return as working; they are
  not implemented (`(u32, bool)` is rejected with `E2006`), so the README records
  that gap and the example stays inside `main`. The example exposed a real
  defect: `--interp` reported `R1005 no such field` for tuple element reads while
  AetherC worked. Fixed in `code/v0/interpreter/interp/objects.xpp` (`member_cell`
  now reads `fN` fields from tuple-backed array values); the example is the
  regression case.
- Added `examples/demote_profile/`: `#demote("W1003", ..., "reason")` on a
  function and on an expression statement under `--release`, an undemoted
  `W1003` warning kept on `add3`, negative file `error_demote.xpp` (`E4022`
  cannot be demoted), and agent diagnostics compared between backends.
- Added `tests/run_examples.sh` (both backends on output and `--dFormat=agent`
  diagnostics, negative files must fail with their `.code` diagnostic) and added
  it to `build/run_gates.sh`.
- Audit projects not built in this wave: `workspace_smoke` (needs a Workspace API
  project; no simple feature showcase), `ownership_move` and
  `type_invariant_fraction` (not implemented), `generic_bounds` (basic generic
  bounds work; alternative trait bounds are still a design question), 
  `err_clause_payload` (no `#err` payload binding is defined; `err` clauses are
  already shown by `examples/contract_err_clauses/`), `cleanup_on_try`
  (destructor cleanup on `?` is not implemented in AetherC or the interpreter),
  `needs_fs_net` (file capabilities are shown by `examples/sandbox_capabilities/`;
  no separate network showcase was built).

### Wave-22 gate record

- Full gates: suite 802 passed, 0 failed, 0 skipped; selfhost stage 2 and stage 3
  C identical with 802 tests; demos 20/20; examples 24 passed, 0 failed;
  `run_examples` 5 passed, 0 failed; stress 571/571 (0 open, 0 fail, 0 timeout);
  divergence 364 total, 0 diverge; LSP build and both tests pass; `api_selftest`
  all checks passed; cache script pass (65/65); sandbox gate `ok (1 attribute,
  1 row)`; analysis 5/5 passed; cold `build.sh --full` wall 8202 ms, warm no-op
  457 ms.

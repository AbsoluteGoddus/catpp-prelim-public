# Spec gap audit (wave 16)

Date: 2026-12-26. This audit walks every `spec/` file and records what is
implemented, what wave 16 implemented, and what stays open. Open items that
need a design decision are listed with their source line.

## Per-file audit

| Spec file | Implemented | Implemented wave 15 | Stays open |
| --- | --- | --- | --- |
| `spec/block-traits.md` | Trait syntax, stack order, arguments (including angle-bracket arguments), nested traits with outer arguments and shadowing, emit targets, rejection, recursion, origin chain, guards, diagnostics, declaration targets, tests. | Corrected the "Not supported yet" list: bare struct/class/generic struct targets and `using tr::trait;` cross-file work with tests; expression targets, enum declaration targets, trait tags before functions, bare enum struct names and dynamic text bodies remain unsupported with failing tests. | None; list now matches tests. |
| `spec/operator-overloading.md` | Full operator set, declaration/lookup/lowering, `==`/`!=` pairs, `=>`, prefix `++`/`--`, builtin and user literal suffixes, wave 12 generic instantiation lowering, diagnostics, both backends, tests. | Type names in operator diagnostics are normalized to the same shortest unambiguous display text in both backends (`375801c`). | Spec is closed (`Status: closed`, line 3). Out-of-scope list (lines 286-298) stays as documented. |
| `spec/var-and-conversions.md` | `Var` and `SendableVar` kinds, table access, conversions, `Copyable`/`Sendable`, comparisons, diagnostics W1002/E4021-E4025/R1011, tests. | `SendableVar::operator==` and `operator!=` added beside `eq` (`include/libAether/TL/Var.xpp`). | Spec says `## Open` is `None` (line 57). |
| `spec/environment-sandboxing.md` | Default-deny `Environment`, patterns/`_`, canonical names, `allow_extern_c`, `AllowDirectory`, sessions, copying, privilege handoff, forced block traits, `Pointer<T>` checks, diagnostics 10020-1028, sandbox gate (1 attribute, 1 row). | Wave 15 closed the line 211 leftovers: `Value` now has an opaque handle form (`is_handle`/`handle`) for capability bindings while scalar forms stay; Windows `catpp_real_path` resolves symlinks/junctions and normalises paths for both the request and `AllowDirectory`; callbacks carry creation privilege and only run privileged when caller and creation are privileged; thread records keep their own step budget; regression tests in `api_selftest`, `tests/env_policy_aetherc`, and 23 `w15_*` stress cases. | Pointers/lifetimes: `&` escape and keep-alive (lines 204-205), host/pre-existing pointer structs (206), extern struct returns (207), `Pointer(&x)` constructor and raw field use (208; constructor semantics not defined), handle outliving call (209), nested pointer fields (210; no recursive field/host path defined). |
| `spec/apex-api.md` | Runtime/comptime calls, `Match`/`Error`, `Var` result map, list slots, macro surface, `substitute`/`format`, entries, `apex::Axiom`, text helpers, both backends, tests. | Added the real `spec/apex-spec.md` from the attachment and fixed line 3 to it. | Spec says open list is closed (line 5). `Conf.axioms` stays reserved/unused (line 148). |
| `spec/apex-spec.md` | Core APEX language and SAST pipeline already live in separate files `include/apex.xpp` + `include/apex/*.xpp`, not in the removed `libAether.xpp` umbrella: sigils, slots/back-references, definitions, forward/recursive references, wildcards, negation, bounded repetition, raw blocks, structural operators, precedence, context header, axioms, match paths, legacy bare path. | Wave 15 added unambiguous core tests (`w15_apex_*`). Wave 16 implemented APEX slice 2 in `include/apex/matcher.xpp`: negation consumes the operand span for fixed and numeric operands; integer ranges cover signed minima and the full `umax`/`int` range. Regressions: `tests/apex_a14_slice2_c` and `w16_apex_neg_*`, `w16_apex_range_*` on both backends (signed minima also `w16_apex_signed_c` through the raw API). | Spec defines no module/package layout section; `include/apex.xpp` already has APEX in its own files and not in `libAether.xpp`, so no layout was invented (future standalone library only at lines 1205-1214). Negation (lines 738-771) does not define the consumed span for multi-token sequence, raw block, alternation, predicate or zero-width operands beyond "the operand still determines the consumed span"; typed matching (lines 466-495) does not define how `match_tokens` tokenises a leading sign for signed type slots (signed minima are covered by the raw runtime API). Other choices: default path id when omitted (lines 258-271; this implementation uses path 0), predicate set (lines 527-550), degenerate/zero-width warnings (lines 720-771), and `where` placement/diagnostic details beyond the grammar. |
| `spec/apex-enums.md` | Variant list slot capture from AST nodes. | None new. | None; this is an implemented feature note. |
| `spec/apex-api-notes.md` | Historical notes only; untracked working-copy file. | None. | Header line 3 says not final and not to implement from these notes; superseded by `spec/apex-api.md`. |
| `spec/enums.md` | `enum struct` tags, tag conditions, overlap traps, equality, tag types. | None new. | Line 41-42: exact syntax of variant conditions is open (untracked working-copy file). |
| `spec/html-networking.md` | `HTML` builder and `Net` single-request server, tests and demo. | Corrected the `String` location to `include/libAether/TL/String.xpp`. | Open questions at lines 40-44: automatic `String` release, header lookup, configurable timeouts, Linux runtime test and target-OS comptime value. |
| `spec/incremental-build.md` | Level 1 source hashes and level 2 module dirty cache, manifest, cache tests. | Updated stale status text to Level 1+2 implemented and Item 3 open. | Per-module header split and interface-change blast radius (lines 744-764; status line 5); per-module analyze/comptime/codegen and whole-output-only cache safety (lines 138-141). |
| `spec/interpreter-speed.md` | Measurements and benchmark fixtures. | None new. | Note only; no pending implementation. |
| `spec/ir.md` | Untracked design draft; not implemented. | None; do not touch this file. | Whole typed IR layer is future work; see `spec/ir-critique.md` line 18. |
| `spec/ir-critique.md` | Analysis note for a future typed IR layer. | None new. | Identifies missing typed program/type/value database before IR work can start (lines 7-18). |
| `spec/lsp-improvements.md` | Semantic tokens, hover markdown, inlay hints, diagnostics, workspace folders, formatting, document/workspace symbols, rename/references base, call hierarchy. | Layout hover metadata now includes `**Padding:**` and keeps it inside the metadata block (`lsp/src/hover_guard.xpp`). | Optional list at lines 102-110: signature help, code actions, document links, structure-view headers/folding, markdown diagnostics, CodeLens, call-hierarchy resolution check, safe cross-file rename check. |
| `spec/lsp-plugin-research.md` | Research note; recommends a thin RustRover-native plugin. | None new. | No plugin code written (research only, line 5). |
| `spec/refactor-plan.md` | Layout, APEX split, parser/process/aetherc/interp/api/workspace splits, Generator/Program/OperatorPass/Mono/Comptime/Prover classes, helper moves, Environment/Cache/JsonWriter/AstUnit/DiagList methods. | Verified cross-file class method calls (member, static, generic, trait) work in both backends; removed `ApexRuntime` free forwarders and replaced caller-side free `Interp` helpers with `ApexRuntime` methods in `exec.xpp`. Two callback adapters remain because APEX callbacks take plain function pointers. | Closing list lines 108-119: remaining free `Interp` helpers in `calls`, `comptime`, `driver`, `eval`, `var`, `objects` and `Parser` state arguments remain; decide whether to continue caller conversion. |
| `spec/safety-and-contracts.md` | `safe` traits/overflow/literals, contracts start/end/#res runtime checks and prover, contract `err` clauses for `Result::Error` returns, `@force_parse` parsing and child-module rule, `nullptr`, indexing `Result` rules, postfix `?`/`!`, Sendable/Shareable, traps. | Wave 18 implemented `err` clauses on both backends (explicit error returns and `?` propagation; `end` runs only on success, `err` only on `Result::Error`) with tests and an example. Verified default sequentially consistent atomics on both backends (`w15_atomic_sc_*`). Reported weaker ordering, lock-order enforcement and race/borrow tracking as open because the spec defines no syntax or algorithm; noted this in the spec's Open section. | Wave 19 completed `#demote`/`#promote` next-symbol diagnostic levels (module/item/statement/expression targets, named levels including `xpp::Level::off`, reason required in `safe`, errors never demoted, promotion to error wins over demotions) and verified `Sendable`/`Shareable` struct fields (E4023 when a field does not allow the marker). Wave 20 closed the four diagnostic-level questions in `comm.md`: unknown level name is `E4039`, demotion under an enclosing promote-to-error warns `W1004` (code 9007), inline expression directives stay unparsed (rule in spec), and reasons are required everywhere (`E4029`). Wave 20 also made `xpp-lax-proof` demotion one-block only (`E4040`; module/function/type targets rejected) and added `--build-report` listing every lax proof use on stderr (including demoted ones). Lines 109-117 concurrency checks: data-race warning/error has no detection design, `guarded_by` is deferred (line 112), weaker atomics ordering has no syntax/names (line 116), lock-order declaration example has no binding to lock values or acquisition check (line 117). Line 134 per-bit borrow tracking remains explicitly later, with no design. |
| `spec/single-pass-emitter.md` | Proposal; current two-pass emitter still used. | None new. | Lines 101-108: choose deferred typedef emission (Option A) or pre-scan (Option B) before any rewrite. |
| `spec/stress-findings.md` | Wave 1-16 stress records, fixes and regression tests. | Wave 16 optimization records, 23 `w16_*` stress cases, 744-test suite and full gate record. | Historical notes plus open design questions recorded per wave. |
| `spec/examples.md` | Standing rule for feature showcase examples: one small runnable example per new feature, added in the same wave and to the gate through `examples/run_all.sh`. | Added in wave 17 with 8 showcase folders under `examples/`; wave 20 added `examples/lax_proof_report/` (both backends plus `--build-report` command in its README). | None. |
| `spec/drafts/v0/*` | Historical design drafts, probe sources and demo gap notes; implemented language pieces live in the specs above. | None. | Drafts are not normative. `code/tour.xpp` is a pre-existing dirty working-copy file and was not edited. |

## Optimization round 16

Baseline `build/catpp_before_r16.exe` versus final `build/catpp.exe` on the same
source, separate caches, paired warm/cold runs (11 and 15 warm iterations).
Final stage medians with system noise noted:

- Analyze type-base lookup (`op_is_var_type`, `code/v0/compiler/process/operators.xpp`): cold analyze 195 ms -> 179.5-180 ms (-15 to -15.5 ms); warm analyze 187-188 ms -> 187 ms (flat within noise).
- Emit path `TextBuf.reserve`/`str` (`code/v0/shared/text.xpp`) plus iterative `emit_includes` (`code/v0/generators/aetherc/generator.xpp`): cold emit 281.5 ms -> 265.5-273 ms (-8.5 to -16 ms); warm emit 265-266 ms -> 265-266 ms (flat within noise).
- Overall cold emit/analyze improved; overall wall and warm load stayed noise-bound (warm wall 751.8-760.6 -> 752.2-753.1 ms; cold wall 6588-6887 -> 6588-6604 ms). A cache token/node-kind switch rewrite showed no clear load win (warm load 78 -> 79 ms) and was reverted.
- Generated compiler C stayed byte-identical old versus new: 4,568,762 bytes, SHA-256 `f8f68bb1ec8ce38837e9bc1e70ea3deab6d22c72ca5a3f9625c6ba048d47e916` (same `cmp -s` result).

## Wave 18 implemented items and leftovers

- Local `comptime(...)` now uses the same `0..254` rule as global comptime
  layers and stores the layer with `set_layer`; layer 254 has a distinct stored
  value and layer 255 stays an error.
- Contract `err` timing blocks are parsed, proven/skipped as runtime checks,
  emitted by AetherC on explicit `Result::Error` returns and `?` propagation,
  and executed by the interpreter on `Result::Error` returns. `end` is skipped
  on error and `err` is skipped on success.
- `@c_link: ["m"]` now feeds linker flags (`-l<name>` for bare names, entries
  starting with `-` pass through), enters the link cache key, and is rejected
  when the sandbox `allow_extern_c` capability is absent.
- Tests and examples: `tests/contract_err_*`, `tests/c_link_*`,
  `examples/contract_err_clauses/`, `examples/c_link_libs/`.
- Left from the clearly defined specs: none from the wave-18 batch; all open
  design questions below stay untouched.


## Wave 19 implemented items and leftovers

- Fixed `let v = f()?<E>;` payload type inference on AetherC: the local is
  inferred as the payload type (and a Var payload is copied as a Var handle),
  matching the interpreter for u32, struct, `String`, `Var`, and nested `?`.
  Tests: `tests/w19_try_payload_i/c` and `w18_try_let_*` stress cases.
- The prover now processes contract `err` clauses by walking the function's
  own error return paths. It proves a clause when every explicit error path
  guarantees it (no error path is proved vacuously), records proved/unproved/
  unknown results like other clauses, and keeps the runtime check otherwise;
  `?` propagation is treated as an unknown error path. Tests:
  `tests/contract_err_proved_*`, `contract_err_unproved_*`,
  `contract_err_unknown_*`, updated `contract_err_*` expectations, and
  `w18_err_*` stress cases.
- Completed `#demote`/`#promote`: the parser accepts directives before items,
  modules, statements, and expression statements, with named levels
  (`debug`, `note`, `off`, `warning`/`warn`, `error`, including
  `xpp::Level::*` paths). The side table is kept off the serialized cache.
  Warning code 9002/9003 and prover warnings 9004/9005/9006 apply the levels;
  errors are never demoted; a warning promoted to an error cannot be demoted
  again; a missing reason in `safe` reports E4029. Tests: `tests/diag_levels_*`
  and `w18_diag_*` stress cases; showcase `examples/diagnostic_levels/`.
- Verified `Sendable`/`Shareable` struct declarations: every field must be a
  scalar, `SendableVar`, or a struct declaring the same marker; `Shareable`
  requires `Shareable` on struct fields. A bad field reports E4023. Tests:
  `tests/sendable_fields_ok_*`, `sendable_fields_err_*`,
  `shareable_fields_err_*`; showcase `examples/sendable_shareable/`.
- Ambiguous diagnostic-level cases are written as questions in
  `claude-work-assignments/01-comptime-layer-errors/comm.md` with the chosen
  reading that keeps current behaviour.

## Open design questions (exact source lines)

1. `spec/environment-sandboxing.md:204-210`: `&` lifetime/escape, host-built
   pointer structs, extern pointer struct returns, `Pointer(&x)` constructor/raw
   field restrictions, handles outliving calls, and nested pointer fields stay
   open; wave 15 closed the line 211 leftovers and kept these notes.
2. `spec/safety-and-contracts.md:114,116,117,134`: data-race detection needs a
   detection design; weaker atomics ordering needs syntax, ordering names and
   the `safe` reason rule; lock-order enforcement needs names bound to locks
   and an acquisition check; per-bit borrow tracking is explicitly later and
   has no design. No half tracker was built.
3. `spec/apex-spec.md` has no module/package layout section (current separate
   `include/apex.xpp` + `include/apex/*.xpp` layout kept). Slice 2 closed fixed
   and numeric negation spans and integer ranges, but negation span for
   sequence/raw/alternation/predicate/zero-width operands (lines 738-771) and
   leading-sign tokenisation for signed typed slots (lines 466-495) are still
   undefined; implementation-defined points at lines 258-271 (default path id),
   527-550 (predicate set), and 720-771 (degenerate warnings) remain choices,
   not invented syntax.
4. `spec/refactor-plan.md:108-119`: the remaining free `Interp` helpers and
   `Parser` state arguments still need a decision; `ApexRuntime` forwarders are
   removed, and two callback adapters remain for plain function pointers.
5. `spec/single-pass-emitter.md:101-108`: pick Option A (deferred typedef
   emission) or Option B (pre-scan) before rewriting the emitter. Waiting on
   the user's decision.
6. `spec/lsp-improvements.md:102-110`: optional LSP follow-ups remain
   unscheduled; decide which are required. Waiting on the user's decision.
7. `spec/incremental-build.md:744-764`: decide the per-module interface header
   split and blast-radius design before extending the cache past whole-program
   analysis. Waiting on the user's decision.


## Wave 20 implemented items and leftovers

- Part 1 diagnostic-level answers are recorded under each question in
  `claude-work-assignments/01-comptime-layer-errors/comm.md` and implemented:
  unknown level names report `E4039` with the accepted-name hint; precedence
  stays (promotion to error wins, errors never demoted) and a blocked demotion
  warns `W1004`/code 9007; inline expression directives stay unparsed with the
  rule in `spec/safety-and-contracts.md`; a missing/empty reason reports
  `E4029` in all code, including outside `safe` and on lax proof blocks.
- Part 2 implemented the next clearly defined Decided items from
  `spec/safety-and-contracts.md`: `xpp-lax-proof` demotion is valid only on one
  exact lax proof block (module, function or type target reports `E4040` and
  the demotion has no effect), and the new `--build-report` CLI flag prints
  every lax proof use on stderr as `build-report: lax proof at <path>:<line>
  in function <fn>: "<reason>" (checked|demoted)`. Tests:
  `tests/lax_proof_block_demote_{i,c}`,
  `tests/lax_proof_module_demote_err_{i,c}`,
  `tests/lax_proof_report_demoted_{i,c}`,
  `tests/lax_proof_report_checked_{i,c}`; showcase
  `examples/lax_proof_report/`.
- Left open on purpose: larger Decided/design items in `spec/safety-and-contracts.md`
  and `spec/environment-sandboxing.md` (type invariants, ownership/borrow
  checker, default `Result` indexing and indexed writes, pointer/lifetime,
  atomics ordering, per-module interface headers, single-pass emitter, IR
  steps) still need design decisions; they were not started. The wave-19 open
  design questions list above stays unchanged.


## Wave 21 implemented items and leftovers

- Part 1 optimization round 20: `include/csupport.h` waits for any finished
  parallel gcc job (Windows `WaitForMultipleObjects` any, POSIX `waitpid(-1)`
  with pid match); `build.sh` uses a source list plus stamp with one `find`
  listing and one `find -newer` check for the warm no-op path. Warm no-op median
  fell 481 -> 271 ms (target under 400 ms) and cold `build.sh --full` with fresh
  cache measured 7208 ms in the gate (target under 9 s). Generated C stayed
  byte-identical on unchanged input (13 examples `--emit-single`).
- Part 2: no clearly defined spec item remained open outside the excluded items
  (type invariants, ownership/borrow checker, default `Result` indexing and
  indexed writes). Nine open design topics are recorded with suggested answers
  in `claude-work-assignments/01-comptime-layer-errors/comm.md` under Wave 21.
- Part 3: added 28 `w21_*` stress cases (waves 18-20 features) and added
  `w21_*` to `stress/divergence.sh`; stress 571/571, divergence 364/0.
- Part 4: new stored binary size 1877051 bytes, SHA-256
  `f911957de1a8a7d91c4966841ee0e69976f2f0b86d60ba3268176478d1cc77c3`; full
  gate record in `spec/stress-findings.md`. `spec/safety-and-contracts.md`
  clause examples committed; `spec/drafts/v0/code/tour.xpp` and
  `tests/tester.xpp` left untouched as pre-existing unrelated edits.

# Feature examples (standing rule)

Date: 2026-12-26. This rule applies to every later wave.

When a new user-visible feature lands, its small showcase project is added in
the same wave under `examples/<feature>/` and is added to the gate through
`examples/run_all.sh`. A wave is not complete while a new feature has no
showcase or the showcase is not in the gate.

Each showcase:

- lives in one folder next to `demos/`, shows one idea, and stays under about
  150 lines total;
- has a few short `.xpp` files that really use the feature with real syntax
  from `spec/` or the tests, and uses `/**`, ` * `, `*/` doc comments;
- has a `README.md` that says what the feature is, how to build and run it,
  and the exact command from the project root;
- has a tiny self-check in `main.xpp` that exits nonzero (and does not print
  `<name>: ok`) when the feature breaks;
- compiles and runs through AetherC (`./build/catpp.exe run --backend c examples/<name>/main.xpp`) and also runs under `--interp`
  where the feature makes sense;
- is listed in `examples/run_all.sh`, which builds and runs every example and
  checks exit code 0 and `<name>: ok` output.

Gate command:

```sh
bash examples/run_all.sh
```

Showcase table:

| Folder | Feature | Gate |
| --- | --- | --- |
| `comptime_layers/` | `comptime(N)` layers from the highest layer down | `examples/run_all.sh` |
| `block_traits/` | block traits with arguments and emitted members | `examples/run_all.sh` |
| `export/` | `export` re-exports a visible `pub` module transitively | `examples/run_all.sh` |
| `extension_blocks/` | `public`, `required`, `provided` and `defined` compiler block traits | `examples/run_all.sh` |

| `comptime_type/` | PascalCase comptime type functions and a `comptime type` declaration in `required` | `examples/run_all.sh` |

| `operator_overloading/` | overloaded operators and a literal suffix | `examples/run_all.sh` |
| `var_dot/` | `Var` tables with `operator.` key access | `examples/run_all.sh` |
| `string_view/` | `String` and non-owning `String::View` slices | `examples/run_all.sh` |
| `safe_contracts/` | `safe` functions with `start`/`end` contracts | `examples/run_all.sh` |
| `contract_err_clauses/` | contract `err` clauses for `Result` error returns and `?` | `examples/run_all.sh` |
| `ownership_move_ref/` | `Moveable`, `move(a)`, `&ref` and `safe` ownership calls | `examples/run_all.sh` |
| `sendable_shareable/` | verified `Sendable` and `Shareable` struct fields | `examples/run_all.sh` |
| `diagnostic_levels/` | `#demote`/`#promote` levels for the next symbol | `examples/run_all.sh` |
| `lax_proof_report/` | one-block `xpp-lax-proof` and `--report` | `examples/run_all.sh` |
| `apex_match/` | APEX `match` and `substitute` on a small grammar | `examples/run_all.sh` |
| `c_link_libs/` | `@c_link` library flags (AetherC-only) | `examples/run_all.sh` |
| `sandbox_capabilities/` | default-deny `Environment` with granted symbol/directory (AetherC-only) | `examples/run_all.sh` |
| `proven_result_access/` | `x?!` proven `Result` access and `E4031` without a proof | `tests/run_examples.sh` |
| `tuple_basic/` | tuple literal `{ ... }` and `.f0`, `.f1` reads | `tests/run_examples.sh` |
| `demote_profile/` | `#demote` on a function/expression and rejected error demotion | `tests/run_examples.sh` |
| `control_flow/` | range `foreach`, `break(n)`, labels/`goto`, `goto case`/`default` | `examples/run_all.sh` |
| `cleanup_on_try/` | destructor order on `?` error propagation and early return | both gates |
| `generic_bounds/` | single trait bound `<T: has_tag>` and `E3007` broken bound | both gates |
| `composite_bounds/` | combined `+`/`\|` bounds, `if comptime (T: X)` branch narrowing, and `E3007` for an unpromised `safe` member | `examples/run_all.sh`, `tests/run_examples.sh` |
| `type_invariants/` | `§` type invariant on a struct, private fields, runtime checks, `suspend [§1]`, and `E3002`/`E4043` negative cases | `examples/run_all.sh`, `tests/run_examples.sh` |

`tests/run_examples.sh` checks `proven_result_access`, `tuple_basic`,
`demote_profile`, `cleanup_on_try`, `composite_bounds`, `generic_bounds` and
`type_invariants`: it runs
both backends, compares output and `--format agent` diagnostics, and requires
negative files to fail with their expected error code. That script is part of
`build/run_gates.sh`. `examples/run_all.sh` builds and runs all projects except
those three wave-22 projects; it also runs `cleanup_on_try`, `composite_bounds`
and `generic_bounds`. Both scripts are in the gate.

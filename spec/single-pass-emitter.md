# Single-pass AetherC emitter design note

Status: proposal only. No emitter rewrite has been started.

## Current pass split

`generate_impl` builds C in two full emitter passes over the merged AST:

1. **Discovery pass** (`emit_core` into a scratch buffer). It records which
   typedefs, includes, helper types, generated declarations and generic
   instances the program needs. The buffer is discarded.
2. **Nested generic loop** (small, ~3.6 ms). It checks and collects generic
   instances that need emission.
3. **Includes and typedef preparation** (~9.3 ms). It orders and deduplicates
   includes and typedefs discovered in pass 1.
4. **Body pass** (real `emit_core` into the output buffer). It emits the same
   declarations again, now in the final order, plus function bodies.
5. **Compose** (~1.3 ms). It joins the prepared pieces into the final C.

Measured on the warm self compile with the round-6 compiler (interpreter
instrumentation around `generate_impl`, 391.9 ms total):

| Part | Time |
|---|---:|
| Discovery `emit_core` | 209.7 ms |
| Nested generic loop | 3.6 ms |
| Includes / typedef prep | 9.3 ms |
| Body `emit_core` | 167.9 ms |
| Compose | 1.3 ms |

Discovery is 53.5% of emitter work. A real single pass removes that work and
could save about 200-210 ms. The estimate is approximate because typedef
ordering and deferred emission add some work to the body pass.

## Why a typedef can need to be emitted before the body

C declarations must appear before their first use. The AST is emitted in source
order, but a type can be discovered while emitting a body that comes earlier
than the type's declaration:

- A local, parameter, field, return type or generic argument can use a struct,
  enum, function pointer, array or tuple type that was not yet seen as a
  declaration in emission order.
- Macro and comptime output can add AST nodes during the build, so an emitted
  function body may reference a generated declaration or a generic instance
  that the parser did not put before it in source order.
- A typedef needed by a generated helper may itself refer to another typedef.

The current discovery pass finds all of these uses first. The preparation
stage then emits typedefs and includes before the body pass. A single body pass
cannot know about a later typedef before it reaches it unless it changes how
declarations are emitted.

## Option A: deferred typedef emission

Keep one body pass, but do not emit typedef declarations inline when a body
first needs them. Put the type in a pending list and emit a forward
declaration or placeholder at the current point. Append the full typedefs in
a separate typedef block after the pass (or at the start of the final file
when pre-declaration is enough).

Changes needed:

- Every type-emitting helper must register a completed or pending typedef and
  return a stable reference to it, instead of writing the full definition.
- Add a typedef queue with deduplication and dependency ordering.
- Emit forward declarations for structs/enums/function pointers where C needs
  them, then full definitions in dependency order.
- Make compose place the typedef block before all function bodies (and before
  any globals that use those types).
- Keep the nested generic loop and include preparation working from the queue,
  not from a scratch pass.

Risk to generated C: **medium to high**. Typedef order, duplicate removal and
forward-declaration spelling can change byte-for-byte even when the program
compiles the same. Struct layouts and recursive pointer types need care.

## Option B: pre-scan across all emitters

Add a small pre-scan that walks the AST and asks the existing emitter helper
routines which typedefs and includes they will need, without writing C. The
pre-scan then runs the existing preparation step, and the single body pass
writes final C directly.

Changes needed:

- Extract the "collect only" branch from each emitter site (function, global,
  expression, type text, generic instance, macro output) into a reusable
  scanner.
- Keep one shared declaration table for the pre-scan and body pass so both
  agree on names and deduplication.
- Remove the second full `emit_core` call and the scratch output buffer.
- Keep compose as a thin assembler of includes, typedefs and the body buffer.

Risk to generated C: **medium**. Any mismatch between the pre-scan and the
body pass can emit a typedef too early or too late. The body pass must use the
same type spelling and order as today. This option keeps the existing
declaration formatting and is less invasive than deferred emission, but it
touches every emitter path that can discover a type.

## Recommended direction

Option A has the larger state-machine change; Option B has the larger audit
surface. Both should first keep the current output buffers and helper
formatting unchanged. Pick one only after the user approves this note.

## Verification

The rewrite must pass all of these:

1. **Byte-identical C for existing inputs**: compile every test case and every
   demo with the old and new compiler and compare generated C with `diff`.
2. **Selfhost stages 2 and 3**: `selfhost.sh` must pass, and stage 2 C and
   stage 3 C must be byte-identical.
3. **Gates**: 566 tests at `-O0`, 20/20 demos, LSP tests, `api_selftest.sh`,
   and a fresh `bash build.sh --full` at or under 11 s.
4. **Timing**: compare warm self-compile time and the `generate_impl` stage
   time against the round-6 baseline (codegen ~417 ms, warm self compile
   ~1110 ms).

## Estimate

- Gain: roughly **200-210 ms** off the warm self compile in the best case.
- Work: large. Both options touch declaration discovery across the whole
  emitter and need careful ordering and output-equality checks. This is not a
  small follow-up to the round-7 micro-optimizations.
- Risk: generated C could differ in typedef order or duplicate handling even
  when the program behaves the same. Byte-identical C checks are the main
  guard.

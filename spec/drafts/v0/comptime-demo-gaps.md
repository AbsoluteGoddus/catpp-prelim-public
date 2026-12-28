# Comptime demo gaps

This file lists what the 8 comptime-dependent rXPP demos need from the comptime
pass. The branch `demo-gaps` does not edit comptime or `exec` code. The lead
worker owns comptime in `E:\Dev\Catpp` and is adding `typeof`, comptime float
and string values and `emit`. After the merge, use this list to finish the
demos.

Baseline in this clone: the parser drops `comptime`/`lax` prefixes and layer
numbers (`parser.xpp` `parse_item_core` and statement prefix loop). There is
no compile-time execution pass. Comptime functions are emitted and called at
runtime, so their `printf` output goes to program stdout. Generic value
arguments fold only simple integer/bool text in `process::mono_fold_text` and
`mono_clone`. `scan_angles` rejects `(`, `)`, `{`, `}` and float tokens, so
type arguments with casts, expressions or struct literals fail to parse.

Run `bash tests/demos.sh demoX` to compare program stdout and exit code with
rXPP. Compiler output from compile-time `printf` goes to `rxpp_compile.out`,
not program stdout.

## demo5

Missing features:
- Compile-time execution of `comptime(0) void announce()` (lines 19-21) and
  `comptime(1) void announce_2()` (lines 25-27), including `printf` side
  effects during compilation.
- Layering: layer 1 calls run before layer 0 calls in the same function, even
  when the source calls layer 0 first (lines 29-33: `announce()` then
  `announce_2()`).
- Calls to layered comptime functions must not be emitted in the runtime
  program. Today catpp prints both messages in program stdout and rXPP does
  not.
- Keep integer folding of `fib(20)` and `corner(5)` (lines 31-32) working.

Smallest form:
- Comptime value kinds: `u32` integer and struct constant (`Point`).
- Input forms: comptime integer literal argument to a comptime function;
  comptime function call statement with no arguments that returns `void`.
- Layering: explicit `comptime(1)` and `comptime(0)` layers; descending layer
  order; stable source order inside a layer; compile-time stdout side effects.

## demo7

Missing features:
- Parse an anonymous structural aggregate return type:
  `comptime { u32* data; usize length; } make_squares()` (line 23). Today the
  parser fails at `{` with E2006.
- Comptime function returning an array literal as a pointer/count aggregate
  (lines 23-25: `return [square(1), square(2), square(3)];`).
- Evaluate explicit `comptime` function for known arguments (lines 8-10, 30).
- `lax comptime` function `add` (lines 13-15): fold `add(2, 3)` (line 34) at
  compile time, keep `add(runtime_input, answer)` (line 33) as a runtime call.
- Compile-time `printf` in `comptime void announce()` (lines 18-20, 29) must
  run during compilation and not be emitted as a runtime call.
- `let values = make_squares();` (line 31) must infer the structural aggregate
  type returned by the comptime call.

Smallest form:
- Comptime value kinds: `u32` integer, array literal of comptime integers,
  structural `{ data pointer; length usize }` aggregate.
- Input forms: comptime function call with integer arguments; `lax comptime`
  call with all-known arguments folds and with unknown runtime argument stays
  runtime; comptime function returning array literal.
- Layering: default comptime layer; compile-time stdout side effects.

## demo8

Missing features:
- Compile-time execution of `comptime(1) void layer_one_a()` (lines 8-10),
  `comptime(1) void layer_one_b()` (lines 12-14) and
  `comptime(0) void layer_zero()` (lines 16-18).
- Layering order: all layer 1 calls run before layer 0, and preserve source
  order inside each layer (lines 21-23 deliberately call `layer_zero()` first,
  but rXPP prints layer 1 first, then layer 0).
- Remove the calls from the runtime program. Today catpp emits all three and
  prints them in program stdout before the runtime message; rXPP prints only
  `runtime: this prints after compilation` in program stdout.

Smallest form:
- Comptime value kinds: none (void functions with no arguments).
- Input forms: comptime call statements with no arguments.
- Layering: explicit `comptime(1)` and `comptime(0)`; descending layer order;
  compile-time stdout side effects.

## demo14

Missing features:
- Generic class constructor substitution: `class Counter<T: type>` with
  `Counter(T start)` (lines 81-98). Current first error is E9999 unknown type
  at `Counter(T start)` (line 85): the constructor parameter `T` is not
  substituted with the instance type `u32` when the generic class clone is
  collected.
- Value generic parameters and constant expressions in type arguments:
  `N: u32`, `M: u32`, `N: bool` (lines 14, 18, 27, 35, 39, 44); `inner<N - 1>`
  (line 19), `sum_to<1 + 4>()` (line 132), `fact<N - 1>()` (line 41),
  `fact<5>()` folding to 120 (line 137), `choose<true>()`/`choose<false>()`
  (lines 134-135).
- Recursive value-generic folding for `fact`.
- `Rep<N: u32>` value parameter used in a method body (`base + N`, line 76).
- `let b2 = make_box(21);` infers `Box<u32>` from a generic return type
  (line 144).
- Generic extension method `keep<T>` bound to `Box<u32>` (lines 99-103, 150).
- Generic comptime call `comptime u32 k = math::identity<u32>(41);` (line 162)
  folds and does not emit a runtime call.

Smallest form:
- Comptime value kinds: `u32`, `bool`, `type` generic parameters.
- Input forms: integer literal, negative? no; constant arithmetic `N - 1`,
  `1 + 4`, bool literal, nested generic call argument, comptime global? no;
  explicit type arguments.
- Layering: default comptime / generic monomorphization; no runtime side
  effects.

## demo15

Missing features:
- Parser must accept expression value arguments inside `<...>`:
  float literals `<5.0>`, `<1.5>` (lines 57, 59), string literals
  `<"hello">` (line 61), struct literals
  `<Vec2 { .x = 1.5, .y = 2.0 }>` (line 63), `null` (line 65), and comptime
  call expressions `<twice(4)>` (line 67). `scan_angles` currently rejects
  `Float`, `(`, `)`, `{`, `}`; the generic call parser needs parsed
  expression `TypeArg` children, not just token slices.
- Float value parameters `X: f64` and `X: f32` with separate specializations
  and compile-time constant division (`return X / 2.0;`, `return X / f32(2.0);`,
  lines 23-30).
- String value parameter `S: c8*` with compile-time indexing `return S[0];`
  (lines 32-35).
- Struct constant value parameter `V: Vec2` with compile-time field access
  `V.x + V.y` (lines 37-40).
- Pointer value parameter `P: Vec2*` accepting `null` and folding
  `P == null` to `true` (lines 42-45).
- Comptime function call as a value argument: `buf_size<twice(4)>()` folds to
  `8` (lines 47-49, 67).
- Generic member pointers on generic struct methods (lines 69-77):
  `&Box<u32>::get` (non-generic method on a generic struct),
  `&Box<u32>::map<u64>` and `&b.map<u64>` (generic method). The branch already
  added generic method pointer parsing/selection for demo21; the non-generic
  `&Box<u32>::get` path still needs a check after the merge.

Smallest form:
- Comptime value kinds: `f64`, `f32`, string literal / `c8*`, struct constant
  (`Vec2`), null pointer / `Vec2*`, `u32` returned by comptime call.
- Input forms: float literal, string literal, struct literal with float
  fields, `null`, comptime function call with integer argument, cast
  `f32(2.0)`; value parameter carried through a `TypeArg`.
- Layering: default comptime / monomorphization; no runtime side effects.

## demo18

Missing features:
- Global `let` type inference: `let inferred = 300;` infers `u16` (line 8).
  Today AetherC reports unknown type at this global.
- Dependency-ordered global initialization (lines 3-6):
  `total = base + 5` reads `base` declared later (line 5);
  `from_call = add_base(1)` depends on `base` through the called function body
  (lines 4-5); `zero` defaults to 0 (line 6); namespace globals `game::score`
  and `game::doubled` (lines 10-13).
- Comptime globals with layers: `comptime u32 N = 4;` (line 15),
  `comptime(2) u32 layers = 2;` (line 16),
  `comptime(1) u32 combined = layers + N;` (line 17). Layer 2 runs before layer
  1, and layer 1 may read layer 2 read-only.
- Comptime global as generic value argument: `plus_one<N>()` (lines 19-20).
  Today AetherC reports no matching overload at line 20; `N` is not folded
  into the type argument before monomorphization.

Smallest form:
- Comptime value kinds: `u32` integer, `u16` inferred global initializer.
- Input forms: global initializer arithmetic (`base + 5`, `score * 2`),
  function call in initializer (`add_base(1)`), bare global `let` with integer
  literal, comptime global identifier used as a value generic argument.
- Layering: explicit `comptime(1)`/`comptime(2)` globals initialized in
  descending layer order; read-only cross-layer reads; dependency order for
  runtime globals including through called functions.

## demo19

Missing features:
- Reference fields in structs and constructor init lists: `u32& ref;`,
  `Holder(u32& r, u32 o) : ref(r), other(o) { }` (lines 3-8), with mutations
  through the reference (`h.set(10)` updates `x`, lines 40-42). Check whether
  the post-merge branch needs C lowering for reference fields (store a
  pointer, dereference on read/write).
- Parse expression type arguments with casts, unary minus, field access and
  enum variants: `pick<Color::Red>()` (line 45), `add<origin.x>()` (line 46),
  `add<u32(4)>()`, `add<u32(u8(3))>()`, `add<u32(-1)>()` (line 47),
  `is_positive<f64(1)>()` (line 48). Today `scan_angles` rejects `(` and `)`
  (E2007/E2004 at line 47).
- Extended constant evaluation: struct field value `origin.x`/`origin.y`
  (lines 13, 46), enum variant value `Color::Red`/`Color::Blue` (line 45),
  integer casts with wrapping (`u32(-1) + 1` wraps to 0, line 47), nested casts
  `u32(u8(3))`, float cast `f64(1)` and float comparison `x > 0.0` (lines
  29-32, 48).
- Comptime reference parameters: `bump<r: u32&>()` and
  `read<r: const u32&>()` (lines 18-19) bound to comptime global `counter`
  (lines 17, 20-22); `bump` mutates `counter` during compile time (`5 -> 8`),
  `after_bump` reads 8, `read_after` returns 9 in layer 2.
- Layering: `comptime(2)` globals and functions run before runtime and in
  layer 2 order (`bumped`, `after_bump`, `read_after` all observe the mutated
  global).

Smallest form:
- Comptime value kinds: enum value (`Color`), struct constant (`Vec2`),
  references to comptime globals (`u32&`, `const u32&`), `u32` and `f64`
  integers/floats.
- Input forms: enum variant path, struct field access, cast call, nested cast,
  unary minus, float literal/cast and comparison; reference parameter type
  `<r: u32&>` / `<r: const u32&>` with a comptime global as the type argument.
- Layering: explicit `comptime(2)` globals/functions; compile-time mutation of
  a layered comptime global; layer 2 order.

## demo21

Status: passes on branch `demo-gaps` without changing comptime or `exec`
code. The non-comptime work added generic overload selection by type/value
kind and runtime argument fit, generic extension overloads, and generic
bound/unbound member pointers with expected signature selection. Lines 37-38
(`comptime u32 ck<T>`, `ck<N>`) and 70-73
(`comptime u32 k = ck<u32>(u32(1));`, `comptime u32 n = ck<7>(u32(1));`) work
in this clone because the existing generic call lowering selects the right
overload and the functions have no compile-time-only side effects.

If the comptime merge changes generic call lowering, keep these needs:
- Generic comptime function overloads selected by type vs value kind and
  runtime argument fit (lines 37-38, 70-73).
- Comptime call with explicit type argument and integer literal folds to a
  constant global (11 and 12 in lines 70-73).
- Generic member pointer syntax `&Box<u32>::run<u64>` and `&b.run<u64>`
  (lines 63-67) must stay working; comptime value kinds here are `type` and
  `u32`.

Smallest form:
- Comptime value kinds: `type` argument and integer literal argument.
- Input forms: generic comptime call with explicit type argument and integer
  literal argument; overload selection by kind/value.
- Layering: default comptime layer; no compile-time side effects.

## Compiler bugs found on branch ct-tests (2026-12-21)

### Bug 1: fold skipped when the call is the last AST node in a file

`interp::annotate_folded`, `annotate_folded_float`, `annotate_folded_str` and
`annotate_flag_both` copy the folded flag/value from the merged unit to the
file unit with the range check `mid >= base && mid < base + units[u].len`.
Node ids are 1-based, so the last node of a unit (`mid == base + len`) is
skipped. A comptime call that is the last node of a file stays un-folded in
the file unit that the generator reads.

Repro (value fold):

```xpp
comptime u32 low() { return 5; };
i32 main() { return i32(low()); };
```

`catpp -g AetherC --run` fails in gcc with `implicit declaration of function
'...__low'` (exit 1) instead of returning 5. `catpp --interp` exits 5.

Repro (void side effect):

```xpp
@c_include: ["stdio.h"];
extern("C") { i32 printf(c8* fmt, ...); };
comptime(1) void f() { printf("hi\n"); };
void main() { f(); };
```

`catpp -g AetherC --run` prints `[comptime] hi` then fails in gcc with
`implicit declaration of function '...__f'`. `catpp --interp` prints
`[comptime] hi` and then `hi` again at runtime.

### Limitation: layer number parsing has no diagnostic

`parser::parse_ct_layer` reads digits only. A non-literal layer
(`comptime(N)`) or a negative layer (`comptime(-1)`) silently becomes layer 0.
The compiler raises no error for these forms. Tests must not expect one.

Repro:

```xpp
comptime(-1) u32 A = 3;
i32 main() { return i32(A); };
```

`catpp -g AetherC --run` exits 3 with no diagnostic.

# v0 — demo inventory

Status: historical reference. Date: 2026-12-19.

The 20 required demo sources now live in `demos/` in this repository, with
expected outputs in `demos/expected/`. rXPP is no longer part of the build or
tests.

Original source: `C:\Users\absol\RustroverProjects\rXPP` (branch `parser-rewrite`).
Scanner note: a scan of `E:\Dev` found **no** `demo*.xpp` files. All demos are in the rXPP repo.

Rule for Catpp v0: v0 must compile every original `demo*.xpp` that rXPP can compile,
unless the user changed a feature on purpose.

## Files found

21 demo files, 1550 lines total:

```
demo.xpp    47    demo8.xpp   29    demo15.xpp  84
demo2.xpp   36    demo9.xpp   42    demo16.xpp  89
demo3.xpp   52    demo10.xpp 187    demo17.xpp  80
demo4.xpp   25    demo11.xpp  95    demo18.xpp  25
demo5.xpp   38    demo12.xpp  58    demo19.xpp  50
demo6.xpp   44    demo13.xpp 131    demo20.xpp 109
demo7.xpp   47    demo14.xpp 174    demo21.xpp  76
```

There is no `demo1.xpp`; `demo.xpp` is the first file.
`demo6.xpp` includes `C:\Users\absol\RustroverProjects\rXPP\test_include.xpp`
(3 lines: `u32 add(u32 a, u32 b) { return a + b; };`).

Copies in `C:\Users\absol\Documents\Codex\rxpp-check\demo6.xpp`, `demo7.xpp` and
`demo8.xpp` are byte-identical to the repo files (checked with `diff -q`).

---

## demo.xpp

Shows: namespaces, modules, a struct, an enum with explicit values, switch with a
jump to another case, `foreach`, and a cast.

Features:
- `namespace math { ... }` — a namespace block with `::` access (`math::square(3)`).
- `module shapes { ... };` — a module block with `pub` items.
- `pub struct Rect { u32 w; u32 h; };`, `pub u32 area(Rect r) { ... }`.
- `enum Color { Red, Green = 4, Blue };` — explicit enum values.
- `switch (v) { 1: { ...; goto 2; }; 2: { ... }; default: { ... }; };`
  — switch on integer, `goto <case value>` case jump.
- `foreach i in 0..n { total += i; };` — range loop over `0..n`.
- `u32(c)` cast, `&&` conditions, `if ... { } else { } ;`.

## demo2.xpp

Shows: a class with constructor and destructor, designated initializers, `using this;`,
and `let` inference.

Features:
- `class Guard { public: ... };` — class with `public:` section.
- Constructor `Guard(u32* c, u32 w) { ... };` and destructor `~Guard() { ... };`.
- Destructor order at block exit (comment: `h` destroyed first, then `g`).
- `Point p = Point { .x = 3, .y = 4 };` — designated initializer.
- `Guard g = Guard(&counter, p.x);` — constructor call form.
- `using this;` inside a method, `this->counter`.
- `let result = counter;` — type inference.

## demo3.xpp

Shows: generic-free `enum struct` with payloads, switch on an enum struct,
methods and constructor/destructor inside a variant, `enum class`.

Features:
- `enum struct Shape { Empty { }; Circle { u32 radius; }; Rect { u32 w; u32 h; } };`
- `switch (s) { Shape::Empty: { ... }; Shape::Circle: { ... }; ... };`
  — per-variant payload access (`s.radius`, `s.w`) after the case.
- `Shape a = Shape::Rect { .w = 2, .h = 5 };` — variant construction.
- `enum class Res { None { }; Handle { u32* counter; Handle(...) { ... }; ~Handle() { ... }; u32 value() { ... }; }; };`
  — methods, constructor and destructor inside a variant; `enum class`.
- `using this;`, `Res r = Res::Handle(&n);`.

## demo4.xpp

Shows: C interop and a simple loop.

Features:
- `@c_include: ["stdio.h", "string.h"];` — list form attribute.
- `extern("C") { i32 puts(c8* s); i32 printf(c8* fmt, ...); usize strlen(c8* s); };`
  — variadic `...` in an extern declaration, `i32`/`usize`/`c8*`.
- `foreach i in 0..3 { ... };`.
- `Point p = Point { .x = 3, .y = 4 };`, `let length = strlen(...)`.

## demo5.xpp

Shows: comptime evaluation and comptime layers.

Features:
- `comptime u32 fib(u32 n) { ... };` — recursive comptime function.
- `comptime Point corner(u32 size) { return Point { .x = size, .y = size * 2 }; };`
  — comptime function returning a struct.
- `comptime(0) void announce() { ... };` and `comptime(1) void announce_2() { ... };`
  — pass layers, layer 1 runs before layer 0.
- `comptime u32 answer = fib(20);` — comptime local binding.
- `Point p = corner(5);` — comptime call with a constant argument.

## demo6.xpp

Shows: anonymous structural types, tuple initialization, `@include` with a comptime
list, array literals.

Features:
- `comptime c8[] demo_files() { return ["test_include.xpp"]; };` — `c8[]` builtin
  pointer/count list type, array literal return.
- `@include demo_files();` — dynamic include from a comptime call.
- `@include ["test_include.xpp"];` — list form include.
- Anonymous type forms (exact lines):
  - `{ u32; c8*; } make_record(u32 value) { return { value, "anonymous record" }; }`
    — unnamed fields; positional tuple init.
  - `comptime { u32; c8*; } compile_time_record() { return { 42, "returned from comptime" }; }`
  - `{ u32 num; c8* ptr; } record = make_record(7);` — named fields, structural
    compatibility with the unnamed form.
  - `{ u32 num; c8* ptr; } updated = { record.num + 1, record.ptr };`
  - `{ u32 num; c8* ptr; } built = compile_time_record();`
- `let numbers = [10, 20, 30];` then `numbers.data[0]`, `numbers.data[2]`.
- `c8[] files = demo_files();` then `files.length`, `files.data[0]`.

## demo7.xpp

Shows: comptime folding, `lax comptime`, comptime aggregate return.

Features:
- `comptime u32 square(u32 value) { ... };`
- `lax comptime u32 add(u32 left, u32 right) { ... };` — folds when arguments are
  known, stays runtime otherwise.
- `comptime void announce() { printf(...); };` — output during compilation.
- `comptime { u32* data; usize length; } make_squares() { return [square(1), square(2), square(3)]; };`
  — anonymous named-field struct, array literal, pointer/count fields.
- `let values = make_squares();`, `values.data[2]`, `values.length`.
- `comptime u32 answer = square(12);`.

## demo8.xpp

Shows: comptime pass order.

Features:
- `comptime(1) void layer_one_a() { ... };`, `comptime(1) void layer_one_b() { ... };`
- `comptime(0) void layer_zero() { ... };`
- Calls in `main` are in layer-0-first order, but layer 1 runs first. Order is
  preserved inside each layer.

## demo9.xpp

Shows: an extension contract with `provide`/`require`/`define` and `extend`.

Features (tab-indented file):
- `struct CircularQueue { u64 count; u64 capacity_value; u64 size() { return this->count; }; u64 capacity() { ... }; };`
- `extension Queue { provide: { ... } require: { ... } define: { ... } };`
  — sections without `}` separators between them; method bodies end with `};`
  or `}` before the next section.
- `using this;` in a provided method; `u64(0) - 1` cast/arithmetic.
- `extend CircularQueue by Queue;`
- `CircularQueue queue = CircularQueue { .count = 4, .capacity_value = 10 };`

## demo10.xpp

Shows: a large extension example with classes, multiple targets, namespaces and
duplicate application.

Features:
- Struct methods `u32 get()`, override of a provided default (`u32 label() { return 100; };`).
- `extension CounterOps { require: { u32 get(); }; provide: { u32 twice() { using this; ... }; u32 label() { ... }; }; define: { u32 plus(u32 amount) { ... }; }; };`
  — `require`/`provide`/`define` with `; ` after each section block.
- Extension methods using other extensions: `this->twice()`, `twice() + get()`.
- `extend Counter by CounterOps, CounterState, CounterExtras;` — multiple extensions
  in one `extend`.
- `extend Counter by CounterOps;` again — duplicate application allowed.
- `extend Pair by CounterOps;` — same extension on a second type.
- Extension inside `namespace geometry { ... };` and `extend Box by BoxArea;` inside it.
- `class Accumulator { public: u32 total; Accumulator(u32 start) { ... }; u32 current() { ... }; };`
  — class target with constructor.
- Pointer receiver extension calls: `Counter* p = &c; p->bump(); p->get();`.
- Designated initializers for struct and namespaced struct (`geometry::Box { ... }`),
  class construction `Accumulator acc = Accumulator(5);`.

## demo11.xpp

Shows: function pointers, signature aliases, `comptime` function pointer, null.

Features:
- Signature alias after a definition, exact lines:
  - `u32 add(u32 a, u32 b) { return a + b; } add_sig;`
  - `u32 sub(u32 a, u32 b) { return a - b; } sub_sig, binary_sig;`
    — two aliases on one function.
  - `bool is_even(u32 x) { return x % 2 == 0; } predicate;`
  - `comptime u32 twice(u32 x) { return x + x; } unary_sig;`
    — alias on a comptime function.
- Inline function-pointer types: `u32(u32) apply_one;`, `bool(u32) test;`,
  `u32 (u32, u32) g = &sub;` (space between return type and parameter list).
- Function-pointer parameter, return and struct field:
  `u32 apply(u32(u32) f, u32 x)`, `u32(u32) pick_unary(bool square_it)`,
  `u32 run_binary(binary_sig f, u32 a, u32 b)`.
- `&name` address-of-function, indirect calls `f(x)`, field calls `ops.combine(a, b)`.
- `null` for function pointers, `==`/`!=` with `null`, `!(empty == null)`.
- `u32(u32) unset;` — uninitialized local function pointer starts as null.

## demo12.xpp

Shows: function pointers to `extern("C")` functions.

Features:
- `@c_include: ["stdlib.h", "string.h"];`
- `extern("C") { usize strlen(c8* s); i32 abs(i32 x); void* malloc(usize size); void free(void* ptr); };`
- `usize(c8*) length_fn = &strlen;`, `i32(i32) abs_fn = &abs;`
- `void*(usize) allocate = &malloc;`
- `void( void*) release = &free;` — space inside the parameter list.
- Passing extern function pointers to `measure` and `apply_i32`.
- Struct fields `usize(c8*) length; i32(i32) magnitude;`, calls with `.` and `->`.
- `null` comparison for function pointers.

## demo13.xpp

Shows: member function pointers — bound and unbound.

Features:
- `method u32(u32) bound = &c.add;` — bound member pointer.
- `method Counter::u32(u32) unbound = &Counter::add;` — unbound member pointer
  with `Type::ret(params)` syntax.
- `method u32() bound_twice;`, `method u32(u32) bound_add;`,
  `method Counter::u32(u32) unbound_add;` — member pointers as struct fields.
- Binding through a pointer: `method u32(u32) via_ptr = &p->add;`.
- Unbound call syntax: `f->(c, n)`, `unbound->(c, 1)`, `unbound->(p, 2)`.
- Bound method call: `f(n)`, `bump(5)`, `twice()`.
- Bound extension method `&c.twice`, unbound extension `&Counter::twice`.
- `method void(u32) bump = &c.bump;` — void bound member pointer.
- Assignment between bound pointers of different target types with the same signature.
- `null` for member pointers; uninitialized locals start as null.

## demo14.xpp

Shows: generics with explicit arguments, type and value parameters, generic structs,
classes and extensions.

Features:
- `T identity<T: type>(T x) { ... };` — type parameter.
- `u32 inner<M: u32>()`, `u32 outer<N: u32>() { return inner<N - 1>(); };`
  — value parameter and constant expression argument.
- `u32 sum_to<N: u32>() { ... for (u32 i = 0; i < N; i = i + 1) { ... }; ... };`
  — C-style `for`.
- `u32 fact<N: u32>() { if N == 0 { return 1; }; return N * fact<N - 1>(); };`
  — constant `if` and recursive instantiation.
- `u32 choose<N: bool>() { if N { return 1; }; ... };` — `bool` value parameter
  and `if N` condition.
- `struct Box<T: type> { T value; T get() { ... }; T replace<U: type>(T next, U ignored) { ... }; };`
  — generic struct, generic method.
- `struct Pair<A: type, B: type> { ... };`, `struct Rep<N: u32> { ... };`.
- `class Counter<T: type> { public: T n; Counter(T start) { ... }; T add(T x) { ... }; void bump(T x) { ... }; };`
- `extension Extra { define: T keep<T: type>(T x) { return x; }; };` and
  `extend Box by Extra;` — generic extension method.
- `Box<u32> make_box(u32 value)`, `u32 read_box(Box<u32> b)`, `Box<u32>* bp = &b;`.
- `struct Outer<T: type> { Pair<T, u64> pair; };` — nested generic type.
- `add<u32>(2, 3)`, `math::twice<u32>(4)`, `sum_to<1 + 4>()`, `choose<true>()`.
- `let b2 = make_box(21);` — inference of the specialized type.
- `comptime u32 k = math::identity<u32>(41);`.

## demo15.xpp

Shows: generic value arguments of many types, and member pointers to generics.

Features:
- `f64 half_f64<X: f64>() { return X / 2.0; };`, `f32 half_f32<X: f32>() { ... };`
  — float value parameters.
- `c8 head<S: c8*>() { return S[0]; };` — string literal value argument,
  `if head<"hello">() != 'h'` — char literal, `c8` indexing.
- `f64 sum_vec<V: Vec2>() { return V.x + V.y; };` with
  `sum_vec<Vec2 { .x = 1.5, .y = 2.0 }>()` — struct constant value argument.
- `bool is_null_vec<P: Vec2*>() { return P == null; };` with `is_null_vec<null>()`
  — pointer value argument.
- `if buf_size<twice(4)>() != 8` — comptime call as a value argument.
- `method Box<u32>::u32() getter = &Box<u32>::get;`
- `method Box<u32>::u32(u64) mapper = &Box<u32>::map<u64>;`
- `method u32(u64) bound_map = &b.map<u64>;`

## demo16.xpp

Shows: non-null references `T&`.

Features:
- `u32& r = x;` — local reference; write-through.
- `void inc(u32& v)`, `void swap(u32& a, u32& b)`, `u32& pick(u32& a, u32& b, bool first)`.
- `u32& point_x(Point& p) { return p.x; };` — reference to a field.
- `u32& px = p.x;`, `Point& p` with auto-dereference for fields.
- `pick(x, y, false) = 44;` — assignment to a call result reference.
- `u32* ptr = &r;` — `&` on a reference gives a pointer.
- `Counter& cr = c;` — reference to a class object.

## demo17.xpp

Shows: read-only references `const T&`.

Features:
- `const u32& cr = x;`, `u32 sum(const u32& a, const u32& b)`.
- `const u32& pick_const(const u32& a, const u32& b, bool first)`.
- `u32 read_point(const Point& p)`, `const u32& point_x_const(const Point& p)`.
- Mutable reference passing to a const reference parameter: `sum(mr, y)`.
- `const u32& cr2 = cr;`.
- `const u32* ptr = &cr;` — pointer to const.
- `u32(const u32&, const u32&) add_fn = &sum;` — function pointer with const
  reference parameters.

## demo18.xpp

Shows: global variables with dependency-ordered initialization, comptime globals.

Features:
- `u32 total = base + 5;` before `u32 base = 10;` — forward reference, ordered init.
- `u32 from_call = add_base(1);` — init depends on a function body.
- `u32 zero;` — zero-initialized global.
- `let inferred = 300;` — global `let`, comment says it infers `u16`.
- `namespace game { pub u32 score = 2; pub u32 doubled = score * 2; };`
- `comptime u32 N = 4;` — comptime global (layer 1).
- `comptime(2) u32 layers = 2;` — layer 2.
- `comptime(1) u32 combined = layers + N;` — reads a higher layer, read-only.
- `u32 from_generic = plus_one<N>();` — comptime global as generic value argument.

## demo19.xpp

Shows: reference fields, constructor initializer list, comptime reference parameters,
and longer constant expressions.

Features:
- `struct Holder { u32& ref; u32 other; Holder(u32& r, u32 o) : ref(r), other(o) { }; ... };`
  — reference field and `: ref(r), other(o)` initializer list in a struct constructor.
- `comptime Vec2 origin = Vec2 { .x = 2, .y = 9 };`, `comptime u32 base = 10;`.
- `comptime(2) u32 bump<r: u32&>() { r += 3; return r; };` — comptime reference
  parameter.
- `comptime(2) u32 read<r: const u32&>() { return r + 1; };`
- `comptime(2) u32 bumped = bump<counter>();`, `comptime(2) u32 after_bump = counter;`,
  `comptime(2) u32 read_after = read<counter>();` — a comptime global passed by
  reference; the change is visible after the call.
- `u32 pick<c: Color>()` with `pick<Color::Red>()` — enum value parameter.
- `add<origin.x>()`, `add<origin.y>()` — field access in a constant argument.
- `add<u32(4)>()`, `add<u32(u8(3))>()`, `add<u32(-1)>()` — nested explicit casts
  in constant arguments (wrap-around).
- `is_positive<f64(1)>()`.

## demo20.xpp

Shows: type checking, overload resolution, literal fitting, casts, C-like conditions.

Features:
- `u32 pick(u8 x)`, `u32 pick(u32 x)`, `u32 pick(f64 x)` — overloads by type.
- `u32 wide(u32 x)` / `u32 wide(u64 x)` — overloads by integer width.
- `u32 lit(i8 x)` / `u32 lit(u16 x)` — literal fitting: `lit(-1)` picks `i8`,
  `lit(500)` picks `u16`.
- `T id<T: type>(T x)` plus `u32 id(u32 x)` — generic and non-generic overload;
  `id(5)` picks the non-generic, `id<u32>(6)` picks the generic.
- `Counter` with two constructors `Counter(u32 start)` and `Counter(u32 a, u32 b)`.
- Method overloads `u32 add(u32 x)` / `u32 add(u32 x, u32 y)`.
- `Tagged(u32 x)` / `Tagged(f64 x)` constructor overloads by type.
- Extension overloads by count:
  `define: u32 twice(u32 x) { ... };` and `define: u32 twice(u32 x, u32 y) { ... };`.
- C-like conditions: `if (x) { } else { return 16; };`, `if (!p) { return 17; };`.
- Pointer conversions: `void* raw = p; u32* back = (u32*)raw;`.
- `const u32 c = 9; u32* q = (u32*)(&c);` — C-style casts, cast of `&c`.
- `i32 negative = -2; if u32(negative) != 4294967294` — signed-to-unsigned cast.
- `u32(u32) step = &id;` — function pointer to an overloaded generic function.

## demo21.xpp

Shows: generic overload resolution.

Features:
- `T choose_kind<T: type>(T x) { return 1; };`
  `u32 choose_kind<N: u32>(u32 x) { return 3; };`
  `u32 choose_kind(u32 x) { return 2; };`
  — same name; selection by comptime kind (`choose_kind<u32>` vs `choose_kind<3>`)
  and by no arguments (`choose_kind(5)`).
- `u32 arity<T: type>(T x)` / `u32 arity<T: type>(T x, T y)` — same generic
  parameters, different arity.
- `u32 exact<T: type>(T x)` / `u32 exact<T: type>(u64 x)` — same parameter count,
  parameter type decides.
- Generic methods in `Box<T: type>`:
  `u32 run<T2: type>(T x)`, `u32 run<T2: type>(T x, T2 y)`,
  `u32 run<T2: type>(u64 x)`, `u32 mix<T2: type>(T x)`, `u32 mix<N: u32>()`,
  `u32 plain(T x)`, `u32 plain<T2: type>(T x)`.
- Extension generic overloads: `ext<T: type>(T x)`, `ext<T: type>(T x, T y)`,
  `ext(u32 x)`.
- `comptime u32 ck<T: type>(T x)` / `comptime u32 ck<N: u32>(u32 x)` — overloaded
  comptime generics; `comptime u32 k = ck<u32>(u32(1));`, `comptime u32 n = ck<7>(u32(1));`.
- Member pointers to specializations:
  `method Box<u32>::u32(u64) m1 = &Box<u32>::run<u64>;`
  `method u32(u32) b1 = &b.run<u64>;`
  `method Box<u32>::u32(u64, u64) ext_ref = &Box<u32>::ext<u64>;`

---

## Coverage against Catpp v0 today

v0 supports: modules, `@static_root`, `@static_include`, `@c_include`,
`extern("C")`, structs with methods, enums, generic `enum struct` with `switch`,
pointers, pointer/count arrays, tuples, function pointers, generics with explicit
arguments (value parameters, constant `if`), extensions with
`require`/`provide`/`define`/`extend`/`using this;` and generic extension methods,
`pub` privacy, overloads by count/type/integer width, `sizeof`/`alignof`.
v0 does not yet have: full static type checking, `comptime`, `typeof`,
`emit`/macros, classes.

Not handled today (assessment from the feature list, not from a compiler run):

| Demo | Blocking feature |
| --- | --- |
| demo.xpp | `namespace`, `foreach`, `goto <case>` in `switch` |
| demo2.xpp | `class` with constructor and destructor |
| demo3.xpp | constructor/destructor/methods inside an `enum class` variant; `enum class` |
| demo4.xpp | `foreach` (everything else is in the v0 set) |
| demo5.xpp | `comptime`, `comptime(0)`/`comptime(1)` |
| demo6.xpp | `comptime`, `@include`, anonymous types, array literals |
| demo7.xpp | `comptime`, `lax comptime` |
| demo8.xpp | `comptime` layers |
| demo10.xpp | `class` target with constructor (extensions themselves are in the set) |
| demo11.xpp | `comptime` function with a signature alias |
| demo13.xpp | member pointers (`method T::...`) |
| demo14.xpp | generic `class` with constructor (generics themselves are in the set) |
| demo15.xpp | float/string/struct/pointer value parameters, member pointers |
| demo16.xpp | references `T&` |
| demo17.xpp | `const T&` references |
| demo18.xpp | `comptime` globals, dependency-ordered global init, global `let` |
| demo19.xpp | reference fields, constructor initializer list, comptime reference parameters |
| demo20.xpp | C-style casts and full type checking; literals fit to `i8`/`u16`; `if (x)`/`if (!p)` forms need a check |
| demo21.xpp | generic overloads chosen by comptime kind, overloaded comptime generics, member pointers |

Likely in the v0 set already (no compiler run done):
- demo9.xpp — extensions with `require`/`provide`/`define`/`extend`, `using this;`,
  struct methods.
- demo12.xpp — `extern("C")`, `@c_include`, function pointers, `null`.

Open points to check with a real v0 parse:
- Signature alias form `u32 f(u32) { ... } alias;` and the two-alias form
  `} sub_sig, binary_sig;` (demo11, demo12 use the plain function-pointer type,
  demo11 uses the alias form).
- Anonymous type with unnamed fields `{ u32; c8*; }` versus named
  `{ u32 num; c8* ptr; }`; the v0 tuple syntax must accept both, and positional
  init `{ value, "..." }`.
- `enum struct` variant payload access after a `switch` case (`s.radius`) and
  variant construction `Shape::Rect { .w = 2, .h = 5 }`.
- `let` global inference to `u16` (demo18).
- C-like `if (x)` and `if (!p)` conditions (demo20).
- Extension section separators: demo9 writes `}` then `require:` without `;`,
  demo10 writes `};` after each section.

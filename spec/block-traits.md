# Block traits

Design source: `spec/safety-and-contracts.md`, section "Traits" under Decided.
This document records the implemented X++ v0 syntax, behaviour and limits.

## Syntax

### Declaration

```xpp
comptime trait name<T: type>(params) { ... };
```

A trait declaration sits next to comptime functions. Its parameter list uses the
same forms as a comptime function:

- value parameters: `u32 value`, `bool flag`;
- type parameters: `<T: type>`, `<T: type, N: u32>`, `Ts: type[]`;
- discard patterns: `u32 _`.

The parentheses are required, also for a trait with no parameters (`trait name()`).
`comptime(N)`, `pub` and `lax` item prefixes are accepted like other
declarations. A trait is stored as a comptime function node with the trait flag
and is not emitted by a backend.

### Application

```xpp
tag { ... };
tag(a, b, c) { ... };
tag<T>(a) { ... };
tag<arg1, arg2, ...> target;
my_trait<"Hello, World!"> module foo { ... };
first second { ... };
first(a) second(b) { ... };
```

The trait tag is a declared trait name or a path whose last segment names a
trait. Arguments are constant expressions. The angle-bracket list `<...>` can
hold type arguments and comptime value arguments; the exact binding rules are in
"Angle-bracket arguments (decided)" below.

Supported targets:

- a plain block: `tag { ... };`
- a struct or class declaration: `tag struct Name { ... };`,
  `tag class Name { ... };`
- a namespace: `tag namespace name { ... };`
- a module: `tag module name { ... };`
- a bare type: `tag Type;` (decided in wave 5; see "Decided (wave 5)")

The trait tag moves to the target's position; the target keeps its original kind,
name and span. A trait applied directly to a function declaration body prefix is
not supported; apply it to a block inside the function body instead.

Multiple tags on one target stack left to right: `first second { ... };`. The
leftmost trait runs first, and the next trait sees the statements or members left
by the previous trait. For the one token shape shared with a function declaration
(`first second(args) { ... }` with no arguments on `first`), `first` must be a
trait declared earlier in the file; otherwise the parser reads it as a function
declaration.

### Angle-bracket arguments (decided)

The application `my_trait<"Hello, World!"> module foo { ... };` is valid. A
trait application may pass its arguments in one angle-bracket list.

**Declaration parameters and order.** A trait declaration keeps its two existing
parameter groups. Parameters are ordered: first the angle-bracket declaration
parameters (`<T: type, N: u32>`) in source order, then the parentheses parameters
(`(s: str, n: u32)`) in source order. A trait has a fixed parameter count, except
a variadic type-array parameter `<Ts: type[]>` in the split form described
below. There are no default values. Every declared parameter must be supplied.
A wrong count reports `E4020` at the trait tag.

**How an application binds its arguments.**

- `tag<arg1, arg2, ...> target` (angle brackets, no parentheses): the angle list
  is the complete argument list. Its items bind the declaration parameters in
  declaration order: angle-bracket parameters first, then parentheses
  parameters. This is the preferred form for new code. It is how
  `my_trait<"Hello, World!"> module foo` passes the string to a trait declared
  `comptime trait my_trait(s: str)`.
- `tag<T>(a, b) target` (both lists): the old split form stays valid with its
  current meaning. Angle items bind angle-bracket declaration parameters;
  parentheses items bind parentheses declaration parameters. Existing code does
  not need to be written differently. For example, `rewrite<i32>(42)` and
  `rewrite<i32, 42>` are equivalent for `comptime trait rewrite<T: type>(T v)`.
- `tag(a, b) target` (only parentheses): binds the parentheses parameters. The
  trait must have no angle-bracket parameters.
- `tag target` (no arguments): requires a trait with no parameters.

**What may appear inside `<...>`.**

- A type item is a type name or type path (including generic type text such as
  `Box<u32>`). A type is a **parameter**, not a value: it binds a declaration
  type parameter `<T: type>` (or a trait-bound type parameter) and is
  substituted as type text. `trait_args` does not return type arguments.
- A value item is a string literal, a number (including a signed number), a
  boolean literal, or a path to a comptime constant or global. It binds a value
  parameter declared in `(params)`, or an existing angle-bracket template value
  parameter such as `<N: u32>` or `<flag: bool>`. Each value item is evaluated as
  a constant expression in the scope of the application. A runtime variable, an
  unknown name, or a non-constant expression reports `E4020` as "not a comptime
  value".
- A type where a value parameter is expected is rejected with `E4020` (a type is
  not a value). A value where a type parameter is expected is rejected with
  `E4020` (a value is not a type). A value whose type does not match the value
  parameter type reports `E4020` as "wrong type" (for example a string for
  `u32` or a number for `str`). Normal numeric widening keeps the same rules as
  comptime calls.
- A variadic `<Ts: type[]>` parameter consumes the remaining angle items in the
  split form and must be the last angle-bracket parameter. The unified
  angle-only form is for fixed parameters; use the split form with a type array.

**Nested trait applications (decided wave 12).** Outer trait parameters are
visible inside nested angle arguments. A nested trait application inside a trait
body resolves names in the enclosing outer trait scope first, then binds the
nested trait's own parameters. An argument expression is evaluated in the outer
scope before the nested parameters exist, so a name shared by both scopes reads
the outer parameter in the argument. Inside the nested trait body, a name in both
scopes resolves to the nested trait's own parameter. This works to two and three
levels (`outer` -> `inner`, and `lvl1` -> `lvl2` -> `lvl3`).

**Nested trait `emit` hoisting (decided wave 13).** An `emit` inside a nested
trait body is hoisted to the enclosing trait's body at its expansion point. The
hoisted emit is placed at the point where the nested trait application appears
in the enclosing trait body, in the order the traits were written, then in
declaration order inside one body. Inner parameters are substituted before the
outer parameters and the enclosing target context is used to parse and emit the
code. This works for two and three levels. A hoisted emit that would land before
a declaration it names is a compile error with one clear code in both backends
(not a cascade); reorder the traits or emits so the declaration comes first.

**Operators in angle arguments (decided wave 10).** Parentheses are required
around an operator expression inside a trait angle argument. The accepted form
is `pick<(Box { .v = 2u32 } + Box { .v = 3u32 }).v>`; operators inside more
complex parenthesized expressions, including comparison `>` such as
`pick<(3u32 > 2u32)>`, stay inside the parentheses. An unparenthesized operator
expression in an angle argument is rejected with `E4014`; the message says to
wrap the operator expression in parentheses. Angle arguments do not use full
expression parsing, so `>` disambiguation inside `<...>` is not attempted.

**Targets.** Arguments belong to the trait application, not to the target.
Binding, evaluation and errors are the same for every target: a block, struct,
class, namespace, module or bare type. Each trait in a stack has its own argument
list: `first<...> second<...> { ... };` binds each list to its own trait. The
arguments are checked before the trait body runs and before any code is emitted.

**Reading arguments in the trait body.** A declared value parameter name is
bound in the trait body, so `s` in the example is the string value. Two builtins
read the value arguments directly:

- `trait_arg_count()` returns the number of value arguments supplied to the
  current trait. Type arguments are skipped.
- `trait_args(index)` returns the value argument at 0-based `index` in
  declaration order (types skipped). A string argument keeps its bytes. A typed
  value argument is rendered by its value the same way string conversion
  renders it elsewhere: `i32 42` gives `"42"`, `-7` gives `"-7"`, `true` gives
  `"true"`, and a large `u64` gives its decimal digits. A negative or too-large
  index, or a non-integer index, is error `E4033` and stops the trait. A trait
  must not read an argument it was not given. This Var text conversion is
  intended for all value kinds, including struct, table and object values:

```xpp
struct Point { i32 x; };
comptime trait describe_struct(Point v) {
    // trait_args(0) is "<Point>".
};
comptime trait describe_table(libAether::TL::Var v) {
    // trait_args(0) is "{a=1}" for a table with entry a = 1, or "{}" when empty.
};
comptime trait describe_object(libAether::TL::Var v) {
    // trait_args(0) is "<Point>" for a Var object holding Point.
};
comptime libAether::TL::Var make_table() {
    libAether::TL::Var t = libAether::TL::Var::table();
    t.a = 1;
    return t;
};
comptime libAether::TL::Var make_point() {
    libAether::TL::Var v = Point { .x = 4 };
    return v;
};
describe_struct<Point { .x = 4 }> module struct_target { };
describe_table<make_table()> module table_target { };
describe_object<make_point()> module object_target { };
```

**Arguments and emitted code.** Value parameters are visible to emitted code by
name substitution, the same way as comptime macros: writing `s` in `emit { ... };`
substitutes the argument source text (for example the string literal
`"Hello, World!"`). Type parameters substitute as type text. A trait can use
`trait_args` or `trait_arg_count` in its body, for example to branch on a string
argument and emit different code. `trait_args` is a trait-body builtin, not a
runtime builtin in emitted code.

**Arguments and the other trait builtins.** Arguments do not change the target.
`trait_block_kind`, `trait_block_start`, `trait_block_end`, `trait_block_text`,
`trait_block_node`, `trait_stmt_count` and `trait_stmt_text` still observe the
same target and current children. `trait_clear` clears the target children but
not the arguments. `trait_reject` still reports `E4018`. A stacked trait sees the
children left by the previous trait, and has its own argument list. Inside a
comptime helper call made by a trait, the current trait's arguments and trait
builtins stay visible.

**Identity, recursion and origin.** Arguments are not part of a trait's identity.
Identity is the trait declaration (definition and name), not the argument list.
Applying the same trait inside its own expansion reports `E4019` even when the
arguments differ. Origin frames record the trait definition span and the
application call span; argument text is not part of a frame's identity. Each
stacked application has its own frame.

## What a trait receives

The trait body executes at comptime like a comptime function call. It receives
its arguments and the target's kind, span and current children through these
host builtins:

| Builtin | Result |
|---|---|
| `trait_arg_count()` | number of value arguments supplied to the current trait (type arguments skipped) |
| `trait_args(index)` | value argument at 0-based `index`; error `E4033` when not supplied |
| `trait_block_kind()` (alias `trait_kind()`) | `"block"`, `"struct"` (also for a class), `"namespace"` or `"module"` |
| `trait_block_start()` | byte offset where the target span starts |
| `trait_block_end()` | byte offset where the target span ends |
| `trait_block_text()` | source slice of the target span |
| `trait_block_node()` | AST node handle for the target (usable with `match_ast`) |
| `trait_stmt_count()` | number of current statements or members |
| `trait_stmt_text(index)` | source slice of child `index` (0-based) |
| `trait_clear()` | clear the target's existing children before appending emitted code |
| `trait_reject(message)` | reject the target with error `E4018` naming the trait |

The target's statements or members are read from the current AST. A stacked
trait therefore sees children appended or cleared by the trait before it.
`trait_block_text()` returns the original target span text.

### Emitting code

The trait body may use the ordinary scoped `emit { ... };` form:

- in a block target, emitted text is parsed as statements;
- in a struct/class target, emitted text is parsed as members;
- in a namespace or module target, emitted text is parsed as declarations.

Each emit block appends its parsed children to the target in source order.
Parameters and type arguments are substituted into emit text the same way as for
comptime macros. `trait_clear()` followed by `emit { ... };` replaces the target
contents. Emits from a trait run before any later stacked trait reads the target.

### Rejection

`trait_reject(message)` stops the trait from changing the target and reports
`E4018` at the trait tag. The diagnostic message includes the trait name and the
supplied message. The origin chain names the trait definition and the call site.

### Origin chain

Emitted trait nodes and tokens carry the same generated origin metadata as macro
emits:

- macro/definition span: the trait declaration;
- emit scope span: the `emit { ... }` inside the trait body;
- call span: the trait tag at the application site;
- generated node span: the trait tag, so diagnostics point at the call site.

Compiler errors and runtime errors in emitted trait code show the trait
definition, the emit scope and the call site through the origin chain.

### Decided (wave 5)

#### Trait on a bare type

- A trait applied to a bare type name is legal: `add_get Box;` applies `add_get`
  to the values of type `Box` (a struct, class, generic struct or enum struct).
  The emitted members are added to that type's declaration; no declaration is
  moved to the application site.
- A template bound names a trait the same way: `use_get<T: add_get>(T x)`.
- Instantiating a template with a concrete type that does not provide a trait
  bound or an operation required by the body is a compile error `E3007`. The
  message names the template, the parameter, the bound (including the missing
  trait name), the operation that needed it and the concrete type. A bare
  `instantiation failed` message is a defect, not a valid diagnostic.

#### Trait-emitted free identifiers

- When a trait macro emits an identifier that is not in scope, compilation fails
  with `E3001` naming the identifier and pointing the primary span at the
  `emit` site inside the trait. The origin chain adds the trait definition and
  the application site. The bad emitted code is not appended, so both backends
  report the same diagnostic and exit code.

## Phase and order rules

Traits expand in the same comptime pass as comptime calls, before type checks
and backend generation need the final code. The pass runs rounds: each round
first expands trait applications present in the AST, then folds comptime calls;
nodes generated in a round are seen in the next round. Generated declarations
and struct members set the declaration-emitted flag, so the symbol table is
rebuilt before generation. Statement emits go through the merged-unit diagnostic
pass.

A trait application inside a comptime function body is expanded normally. A
trait application inside another trait's emitted code is expanded in the next
round.

## Guard rules

- A trait may apply another trait, either with a trait application in its body or
  by emitting a trait application. Different traits in a chain are allowed.
- A trait that applies itself (directly in its body or through its emitted code)
  fails with `E4019` and names the recursive trait and the depth limit.
- Trait expansion shares the macro depth limit of 8
  (`ct_macro_depth_limit()`). A chain deeper than the limit also reports
  `E4019` rather than hanging.
- Arguments are not part of trait identity: the recursion guard matches the
  trait definition/name, not its argument list.
- An unknown trait, a wrong argument count or type, a non-constant argument, a
  comptime failure in the trait body or an emit parse error reports `E4020` at
  the trait tag. Reading an argument that was not given reports `E4033`.

## Diagnostics

| Code | Meaning |
|---|---|
| `E4018` | Block trait rejected the block (`trait_reject` called) |
| `E4019` | Block trait recursion or expansion depth limit reached |
| `E4020` | Bad block trait application: unknown trait, wrong argument count or type, non-constant argument, comptime failure or emit parse error |
| `E4033` | Trait read an argument it was not given (`trait_args` index out of range) |
| `E4014` | Operator expression in a trait angle argument is not parenthesized; wrap it in `( ... )` |

## Implementation order used

1. AST and parser: `TraitApply` node kind, `is_trait` flag, trait declaration
   parsing, application stacking and target parsing for blocks, struct/class,
   namespace and module (`17fd8a3`).
2. Interpreter expansion: trait body calls, block builtins, scoped emit appending,
   `trait_clear`, left-to-right stacking, comptime pass rounds and declaration
   reanalysis (`ccedcac`).
3. Guards and diagnostics: rejection `E4018`, recursion/limit `E4019`, bad
   application `E4020`, origin frames and tests for reject, recursion and origin
   (`d2998d8`).
4. Declaration targets: tests for class, namespace and module targets
   (`9bb6a7d`).
5. Documentation and error catalog: this file, the link from
   `spec/safety-and-contracts.md` and the error-catalog rows.

## Not supported yet

- Trait application on an expression, or directly on an enum declaration, is
  not supported. Supported declaration targets are a block, a struct, a class,
  a namespace, a module, and a bare type name for a struct, class or generic
  struct. A bare enum struct name still fails with `E4020`; use the declaration
  form `tag enum struct Name { ... };` only when enum declaration targets are
  supported.
- A trait tag directly before a function declaration (`tag f() { ... };`) is not
  supported; use a block inside the function body.
- Dynamic trait bodies cannot build new statements from strings; emitted text is
  static source with parameter and type-argument substitution.

## Tests

Each required case has both an interpreter test (`_i`) and an AetherC test
(`_aetherc`) where it applies: `trait_append`, `trait_rewrite`,
`trait_stack_order`, `trait_reject`, `trait_recursion`, `trait_origin`,
`trait_class`. Additional tests cover block-info builtins (`trait_info`) and
nested traits in emitted code and comptime function bodies (`trait_nested`).
A trait body can call the APEX API (`libAether::APEX::match`, `substitute`,
`format`) at comptime and read slot values from the returned `Var` table.
Tests: `apex_trait_apex_aetherc` and `apex_trait_apex_i`.

Angle-bracket arguments are covered by `trait_args_module` (the exact
`my_trait<"Hello, World!"> module foo` form with a string argument that changes
emitted code), plus error tests for wrong count, wrong type, non-comptime value
and out-of-range argument reads (`E4020` / `E4033`).


## Compiler block traits

`public`, `required`, `provided` and `defined` are compiler block traits
written without a colon. They work anywhere a body can sit:

```
public { ... };
required { ... };
provided { ... };
defined { ... };
```

- `public` marks every declaration inside it `pub`.
- In an extension, `required { ... };` is the old `require:` section,
  `provided { ... };` is the old `provide:` section and `defined { ... };` is
  the old `define:` section. A single method may follow the trait without a
  brace block: `defined Type name(params) { ... };`.
- Old colon section labels are rejected with a help line that names the block
  trait form.
- `required` methods have no body and state a method that the extended type
  provides.

## Comptime type functions

A comptime function that returns `type` is named in PascalCase and is written
without `()` in type positions:

```
comptime type GetFirstType<Ts: type[]>() { return Ts[0]; };
struct Pair { GetFirstType<u32, f64> first; };
```

Zero-argument type functions can also use a bare name in a type position:
`ptr_t`. Legacy lowercase names and the `()` spelling in type positions stay
accepted. Inside a `required` block, `comptime type ptr_t();` declares an
abstract type name. Later signatures in the same block can use it:
`Result<ptr_t(), AllocatorError> allocate(usize amount);`.

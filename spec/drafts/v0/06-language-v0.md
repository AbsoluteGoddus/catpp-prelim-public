# 06 — X++ language: what Catpp can use vs what Catpp supports

Status: `[agreed]` These are two different things:

Note: rXPP is retired and is no longer part of the build or tests. Catpp now
builds itself from the stored Catpp binary. Older rXPP notes in this draft are
historical.

1. **What Catpp can use to build itself** — features of the X++ subset that
   Catpp supports. This is not limited to the v0 subset.
2. **What Catpp v0 supports as a compiler** — a fixed, small v0 subset that the
   compiler, interpreter and generators accept.

## v0 supported subset

| Feature | In v0 | Notes |
|---|---|---|
| Scalar types (`u8`..`u64`, `i8`..`i64`, `usize`, `isize`, `f32`, `f64`, `c8`, `c32`, `bool`, `void`) | yes | |
| Pointers `T*`, `const T*` | yes | |
| References `T&`, `const T&` | yes | |
| `c8*` strings, string literals, indexes | yes | |
| Pointer/count arrays (`{ T* data; usize length; }`) | yes | Array literals plus explicit pointer/count structs |
| `struct` with fields and methods | yes | |
| `enum` (plain) | yes | |
| `enum struct` | yes (`[agreed]`) | payload/variants; also used for result types. Rules below. |
| `enum class` | no | Classes are not handled by v0 |
| `class`, constructors, destructors | no | v0 uses `struct` only |
| Modules and file modules | yes (`[agreed]`) | Core to the language. A file is an implicit module named by its stem. Rules below. |
| Nested namespaces `namespace a::b { ... }` | yes | |
| Globals and `let` | yes | |
| Control flow: `if`/`else`, `while`, `for`, `switch`, `return`, `break`, `continue` | yes | |
| `using` | yes | for names and `using this;` |
| `extern("C")`, `@c_include`, `@c_link` | yes | for C stdio and Arena's allocation calls. The interpreter can call C too (`02-pipeline.md`). See the `extern("C")` rules below. |
| `argc`/`argv` | yes (`[agreed]`) | `i32 main(i32 argc, c8** argv)` (`[proposed]` form). Run arguments after `--`. |
| `libAether::v0::print` | yes (`[agreed]`) | `print(c8* fmt, ...)`. Calls the C backend for now, through the router (`02-pipeline.md`). |
| Generics with explicit `<T: type>` and value parameters, explicit `<...>` calls | yes | Catpp uses generic containers and helpers |
| Overloading (free functions and methods) | yes | |
| `operator.` and `operator->` | yes | Member-access fallback and arrow chaining; rules below. |
| Ternary `cond ? a : b` | yes | C++ precedence and associativity; `bool` condition and same arm type. Rules below. |
| `extension` / `extend ... by ...` (`require`, `provide`, `define`) | yes (`[agreed]`) | Form: `extension Queue { ... }; extend CircularQueue by Queue;` |
| Function pointers | yes (`[agreed]`) | |
| `@static_include` | yes (`[agreed]`) | Compile-time file include, like `#include ""` in C++. Core to the language. See below. |
| `class` | later | |
| Member pointers | later | |
| `comptime` functions, `comptime` globals, layers | later | The interpreter replaces the old comptime method. Plan only. |
| `@include` (dynamic) | later | |
| `emit`, `typeof`, token macros | later | See `07-macros-apex.md`. |

## `extern("C")` in v0

- `extern("C") Type name(params) { ... };` defines a function. The C symbol is
  exactly the X++ name (no name mangling), so C code can call it. It is a
  normal X++ function, not a C import. Both backends run it.
- A bodyless declaration pulls a C function in:
  `extern("C") Type name(params);` or `extern("C") { Type name(params); ... };`.
  The C name is used without mangling.
- A bodyless declaration without `extern("C")` is an error.
- A bodyless `extern("C")` declaration that is called must match a definition
  in the program, a declaration in a local `@c_include` header, or a known C
  library symbol. If it matches none, the compiler reports `R1006`
  (`unknown extern C function`) in both backends; a raw C compiler error must
  not reach the user.
- A bodyless `extern("C")` predeclaration and an `extern("C")` definition of
  the same function are accepted together when their signatures agree (return
  type, parameter types and `...`). If the signatures differ, the compiler
  reports `E2006` (`extern("C") declaration and definition of \`name\` have
  different signatures`) with a help line. The definition then serves calls to
  the name; it is not ambiguous.
- The old form `extern "C"` (without parentheses) is a syntax error, E2010,
  in every position. Write only `extern("C")` for blocks, namespaces and
  single declarations; this also applies to macro- and trait-emitted code.
- The interpreter (`--interp`) routes these bodyless C externs without a
  host library: `print`, `printf`, `puts`, `strlen`, `abs`, `malloc`,
  `calloc`, `realloc`, `free`, `memcpy`, `getenv`, `getcwd`, the `catpp_*`
  allocation, `Var`, filesystem, `write_file` and `read_file` helpers, and the
  math functions `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sinh`,
  `cosh`, `tanh`, `sqrt`, `pow`, `floor`, `ceil`, `round`, `trunc`, `fabs`,
  `fmod`, `exp`, `exp2`, `log`, `log10`, `log2`, `hypot`, `fmin`, `fmax`,
  `copysign` and `cbrt`. It also routes `putchar`, `getchar` and `fflush`,
  which use the `AllowStdio` sandbox capability when a policy is active.
- All other bodyless C externs remain unsupported in `--interp` and report
  `R1006` (`unknown extern C function`). This includes formatted stdio such
  as `fprintf`, `sprintf`, `snprintf`, `vprintf`, `scanf` and `sscanf`, file
  stdio such as `fopen`, `fclose`, `fgets`, `fread` and `fwrite`, string and
  memory functions other than `strlen` and `memcpy` (for example `strcmp`,
  `strcpy`, `memset`, `memmove`), `qsort`, `bsearch`, `rand`, `srand`,
  `atoi`, `strtod`, OS socket and thread APIs, and user C functions supplied
  only by an `@c_include` header. Build those programs with `-g AetherC`
  instead.

## Block traits and their arguments

- A trait declaration is `comptime trait name<T: type>(params) { ... };`.
  Parameters are ordered: angle-bracket parameters first (types and template
  values), then parentheses value parameters. There are no defaults; every
  parameter must be supplied.
- A trait application may pass arguments in one angle-bracket list:
  `my_trait<"Hello, World!"> module foo { ... };`. With no parentheses, the
  items bind all trait parameters in declaration order. The old split form
  `tag<T>(a)` stays valid: angle items bind angle-bracket parameters and
  parentheses items bind parentheses parameters.
- Inside `<...>`, a type name binds a type parameter and is not a value; a
  comptime value (string, number, boolean, comptime constant or global) binds a
  value or template value parameter. Wrong count, wrong type, a type in a value
  position or a non-comptime name report `E4020` at the trait tag.
- A trait body reads values by parameter name or with `trait_args(index)` and
  `trait_arg_count()`; reading an argument it was not given reports `E4033`.
  Value parameters are substituted by name in emitted code. Arguments work the
  same for block, struct, class, namespace, module and bare-type targets, and are
  not part of trait identity for recursion.
- Full rules: `spec/block-traits.md`.

## Modules and files

`[agreed]` These are the module rules. rXPP enforces them as of 2026-12-19
(edited in the rXPP repo; 206 tests pass).

1. **A file is an implicit module.** The module name is the file stem:
   `test.xpp` is module `test`. Everything in a file MUST be inside a module:
   items written at file top level belong to that file's root module. From
   outside, the contents are reachable as `test::*` (for example
   `test::main`). Unqualified names inside the same file still resolve.
2. **Module names do not need to match file names.** A file can hold several
   modules.
3. **Modules nest and repeat.** A module can contain other modules. A file's
   root module can contain several modules. A top-level `module foo { ... };`
   in `test.xpp` is a child of the file module by default, so its contents
   are `test::foo::*`; the short name `foo::x` still works inside the file.
4. **`@static_root: true` replaces the root module.** It is written inside a
   top-level module body and can be used only once per file:

```xpp
// test.xpp
module foo {
    @static_root: true;
    pub i32 answer() { return 42; };
};
```

   Now `foo` is the root module of `test.xpp` (not `test::foo`), so the
   contents are reached as `foo::*`. Items outside that module stay in the
   implicit file module. `main` may be inside the root module.
5. **Errors:** `@static_root` outside a module body, on a nested module, with
   a value other than `true`, or used twice in one file is a compile error.
6. **Included files** (`@static_include` or `@include`) are each their own
   implicit module named by their stem. So items of `other.xpp` are reached
   as `other::*`; files with the same stem merge. `pub` / private rules
   apply across files as across modules.

## enum struct rules in v0

`[agreed]` These rules follow rXPP (`demo3.xpp`), plus one stricter rule:

- Variants are data-only: zero fields or named fields (one or more).
- Construction: `Shape::Rect { .w = 2, .h = 5 };` for a payload variant,
  `Shape::Empty;` for an empty variant.
- Fields are read through the value after a `switch` case matches the variant.
- `switch` uses `Type::Variant:` cases and has no fallthrough.
- **Exhaustiveness is checked:** a `switch` on an `enum struct` must have a
  case for every variant, or a `default:` case. A missing variant is a
  compile error (`E4xxx`). This is stricter than rXPP today.
- `default:` is allowed; it handles the variants that have no case.
- No methods, constructors or destructors in variants (that is `enum class`,
  out of v0).
- Variant fields cannot be references.

```xpp
enum struct Shape {
    Empty { };
    Circle { u32 radius; };
    Rect { u32 w; u32 h; };
};

Shape a = Shape::Rect { .w = 2, .h = 5 };
switch (a) {
    Shape::Empty: { };
    Shape::Circle: { };
    Shape::Rect: { a.w + a.h; };
};
```

## `operator.` and `operator->` in v0

Both operators follow the X++ theory: `operator.` is the lowest-priority member
fallback and `operator->` is the C++-style arrow. A visible field or method
always wins; `operator.` is used only when normal member lookup fails.

Syntax on a struct (the same declarations work inside an extension's `define:`
section):

```xpp
i32& operator.(c8* name) { ... };
Slot* operator->() { ... };
```

The operator spelling is written directly as the method name. This follows the
existing method syntax and existing extension rules (`extend Type by Ext;`), and
lets both backends treat the operators as ordinary methods without new keywords.

Rules:

- `operator.` has one parameter of type `c8*` (also accepts `const c8*`) and
  returns a non-void reference `T&`. The reference names the member cell, so
  reads, writes and method calls through the fallback operate on that cell.
- `operator->` takes no parameters and returns a pointer or a non-void reference
  or value whose type has its own `operator->`. A chain repeats until a real
  pointer is reached. A missing operator, a broken chain, or a chain that loops
  before reaching a pointer is a compile error (`E4007`).
- `this` is a pointer, as in rXPP; `this.field` is ordinary pointer member
  access. Runtime reflection is an ordinary `extend Type by runtime` extension
  with an `operator.` implementation, with no compiler privileges.

## Ternary `cond ? a : b` in v0

The conditional operator follows C++ syntax, meaning, precedence and
associativity:

```xpp
i32 x = ok ? 10 : 20;
i32 y = a ? b : c ? d : e; // a ? b : (c ? d : e)
bool z = flag || other ? true : false; // (flag || other) ? true : false
```

Rules:

- `?` that has a matching `:` later in the same expression is the ternary
  operator. A bare postfix `?` with no matching `:` keeps its Result propagation
  meaning (`value?` and `value?[T]`).
- Precedence is below `||` and above assignment and `=>`; the operator is
  right-associative, so nested ternaries group to the right.
- The condition must be `bool`. There is no implicit integer-to-bool conversion,
  so `n ? 1 : 2` with `i32 n` is an error (E4014).
- Both arms must have the same result type. Different arm types are an error
  (E4014) at the second arm span; there is no common-type fallback.
- The result is an ordinary value and works in `let`, `return`, call arguments,
  `switch` arm bodies and `comptime` expressions. Only the selected arm is
  evaluated.

## @static_include in v0

`[agreed]` `@static_include: ["file.xpp"];` is allowed in v0 source. It is a
core part of the language. It works like `#include ""` in C++: the compiler
reads the named file at compile time, before names are resolved, so the
compiler can be a collection of multiple files. Paths are relative to the
file that has the directive.

- Each included file is its own implicit module named by its stem (see
  "Modules and files" above).
- Duplicate includes and cycles are skipped.
- `module name { ... };` blocks are the unit of names and visibility.
  `@static_include` only brings the file into the build.
- Later, a `builder.xpp` can generate a list for the dynamic `@include`. That
  is a later milestone, not v0.

## rXPP gaps to check (probe)

Write small X++ probe programs first, run them through rXPP, and list failures.
Expected needs:

1. **File I/O** — `fopen`/`fread`/`fwrite`/`fclose` via `extern("C")` and
   `@c_include: ["stdio.h"];`. Check `c8*` file paths, `FILE*`, and size types.
2. **Memory** — `malloc`/`calloc`/`free` through `extern("C")` for Arena.
3. **Strings** — building strings, comparing, escaping, printing.
4. **Arrays** — Catpp's token array, AST node array, error list. Pointer/count
   arrays allocate and free at scope exit in rXPP; check whether a growable
   array is possible with the allocator.
5. **`sizeof`/`alignof`** — see below.
6. **Extensions on structs** — `Allocator` as an extension with `require`,
   `provide`, `define` methods, applied to `Arena` with
   `extend Arena by Allocator;`.
7. **Generics** — generic helpers that take `Allocator&` and return `T*`.
8. **Modules** — rXPP has `module name { ... };`; check that multi-file Catpp
   builds work with it.
9. **`FILE*` and opaque C types** — Can `extern("C")` declare opaque pointers?
   Check `void*` and `FILE*`.
10. **Global initialization** — prefer passing a `Context` struct by reference.

Record probe results in a new file `10-rxpp-gaps.md` when we run them.

## sizeof/alignof

`[agreed]` X++ does not have `sizeof`/`alignof` now. Those would need comptime
reflection, which is not supported yet. The Arena needs sizes and alignment.
Decision: use option A below (compiler builtins lowered per type) plus typed
helpers on top. This can change later if needed.

Options:

- **A. Compiler builtins `sizeof(T)` / `alignof(T)`.** Not full comptime
  reflection. rXPP knows every type's C size and alignment during C
  generation, so `sizeof(T)` can lower to `sizeof(<C type>)`. Catpp supports the
  same rule in its interpreter (value sizes from its type table) and in
  generators. Works for all sized types without reflection. v0 could add this
  small builtin to rXPP.
- **B. Typed allocation helpers inside the allocator extension.** The caller
  writes `allocator.alloc_type<T>(count)` instead of `alloc(sizeof(T) * count,
  alignof(T))`. The compiler knows `T` at each call. Still needs a way to get
  the byte size inside the implementation, so this reduces to A or needs
  built-in support in the compiler.
- **C. Fixed layout rules in the language.** Define sizes in the spec and make
  `sizeof` a later comptime feature. Then v0 allocators use explicit sizes
  where the caller computes them, and typed helpers come later. More manual
  and error-prone.

Chosen: option A with typed helpers on top (like B). `sizeof` and `alignof`
stay non-comptime builtins that lower per type; they do not need general
comptime reflection. This also helps the generator layout and the interpreter
value model. Needs rXPP work before M1.

## Extensions in v0

Catpp uses extensions where applicable:

- `Allocator` extension, with `require`/`provide`/`define`, applied to `Arena`.
- Generator interface: extensions give a shared interface for changing
  backends. Each generator implements that interface against the AST.
- Compiler passes may use extensions too, if it helps (`[open]`).

## Open questions

- Does Catpp v0 need member pointers? Proposal: no.

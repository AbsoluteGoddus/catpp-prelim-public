# 10 — M0: rXPP probe and gaps

Historical note: rXPP is retired and is no longer part of the build or tests.
The probe results below are kept as history.

Date: 2026-12-19. rXPP used: `C:/Users/absol/RustroverProjects/rXPP`,
branch `parser-rewrite`, binary `target/debug/rXPP.exe`.

All probe programs are in `probes/`. Run one from that folder with
`rXPP.exe <name>.xpp --run`. rXPP writes `<name>.c` and `<name>.exe` next to
the source; they were deleted after the runs.

## Probe results

| # | Probe | Feature | Result before fixes | Result now |
|---|---|---|---|---|
| 1 | `probe_io.xpp` | `fopen`/`fwrite`/`fread`/`fclose` via `extern("C")` | works after two casts (see notes) | works, exit 0 |
| 2 | `probe_mem.xpp` | `malloc`/`calloc`/`realloc`/`free`, `void*` casts | works | works, exit 0 |
| 3 | `probe_str.xpp` | literals, escapes, `strlen`, `strcmp`, `printf` | works | works, exit 0 |
| 4 | `probe_arrays.xpp` | array literals, `.data`/`.length`, growable `TokenBuf` with `realloc` | fails (type inference, const, dtor bug; see notes) | works, exit 0 |
| 5 | `probe_sizeof.xpp` | `sizeof`/`alignof` | **fails**: unknown function `sizeof` | **fixed**, works, exit 0 |
| 6 | `probe_ext.xpp` | extension `require`/`provide`/`define`, `using this`, override, struct method overloads | works | works, exit 0 |
| 7 | `probe_generics.xpp` | `<T: type>`, `<N: u32>`, folded `if`, allocator struct by reference | fails only on `sizeof` | works, exit 0 |
| 8a | `probe_modules_a.xpp` + `probe_modules_b.xpp` | `@static_include`, implicit file module `probe_modules_b::value`, nested `probe_modules_b::inner::add` | works with `pub` | works, exit 0 |
| 8b | `probe_modules_root.xpp` | `@static_root: true` replaces the file root | works | works, exit 0 |
| 9 | `probe_opaque.xpp` | `void*` for `FILE*`-like C handles, helper taking `void*` | works | works, exit 0 |
| 10 | `probe_ctx.xpp` | globals, dependency-ordered init, `Context&` by reference | works | works, exit 0 |
| 11 | `probe_print.xpp` + `print_c.h` | variadic `extern("C")` inside a module, called from another module | **fails**: private; header not found | works with `pub extern("C")` and `"./print_c.h"`, exit 0 |
| 11b | `probe_generic_result.xpp` | generic `enum struct Result<T, E>`: variant construction and `switch` tags | **fails**: parse error at `Result<..>::Success {` | **fixed**, works, exit 0 |
| 12 | `probe_argv.xpp` | `i32 main(i32 argc, c8** argv)` | **fails**: `main` with parameters not supported | **fixed**, works, exit 0 |

## Fixes made in rXPP

1. **`sizeof(T)` / `alignof(T)`** (`ast.rs`, `parser.rs`, `mono.rs`, `cgen.rs`).
   New expression `Expr::SizeOf { ty, align, span }`, parsed in `parse_primary`
   as `sizeof(Type)` / `alignof(Type)`. It takes a type, not an expression.
   Result type is `usize`. In C it lowers to `((size_t)sizeof(<C type>))` /
   `((size_t)_Alignof(<C type>))` using the existing `c_of_ty` mapping. Type
   names inside it are reached (`collect_refs`) and monomorphized
   (`rewrite_type`). `void` gives the error
   `` `sizeof`/`alignof` cannot be used on `void` ``.
2. **`main(i32 argc, c8** argv)`** (`cgen.rs`). The generated C `main` is
   `int main(int argc, char** argv)` and passes `argc, argv` to the X++
   `main`. Any other parameter list is an error:
   `` a `main` must be `i32 main()` or `i32 main(i32 argc, c8** argv)` ``.
   `i32 main()` and demos behave as before.
3. **Generic enum struct variants** (`parser.rs`, `mono.rs`, `cgen.rs`).
   `Result<u32, E>::Success { .val = v }` now parses (the generic type
   arguments and the `::Variant` name in a direct initializer). During
   monomorphization the owner type is instantiated and the variant name is
   kept. `Result<u32, E>::Success:` as a `switch` tag is rewritten to the
   specialized variant path. Needed for the agreed `Result<T, E>` result type.

Unit tests added in `src/compiler/cgen.rs`:
`sizeof_and_alignof_lower_to_c_sizeof`, `main_forwards_argc_and_argv`,
`generic_enum_struct_variant_init_and_switch_run`.
`cargo test`: **209 passed; 0 failed** (206 before, +3). `demo3.xpp --run`
still exits 30.

## Findings that are not code gaps (write code this way)

- **Array literal elements default to the smallest unsigned type.** `[10, 20, 30]`
  becomes `[3]u8`. Write `[u32(10), u32(20), u32(30)]` or give a contextual
  target type (`{ u32* data; usize length; } v = [u32(4), u32(5)];` — but see
  the next point). Contextual array literals to a named pointer/count struct
  also work.
- **`.data` of an array literal is `T const*`.** Passing it to a C function
  that takes `void*` or storing it in `T*` needs an explicit cast:
  `(void*)out.data`, `(u32*)nums.data`. Reads need no cast.
- **An anonymous pointer/count struct gets an automatic free at scope exit.**
  `{ u32* data; usize length; } view = { nums.data, nums.length };` aliases the
  same allocation as `nums`; both are freed → heap corruption. Use a **named**
  struct (`struct TokenView { u32* data; usize length; };`) for views and
  slices. A named struct has no automatic free. This matters for Catpp:
  pointer/count views should be named structs, not anonymous shapes.
- **`extern("C")` inside a module is private to that module** unless written
  `pub extern("C") { ... };`. `pub` goes before `extern`, not on the function.
- **Included files are modules named by their stem**; to be named from another
  module an item needs `pub`, including nested modules (`pub module inner {`).
- No fixed-size local arrays (`u8 buf[8];`) and no `?:` ternary in rXPP. Use
  array literals or pointer/count structs, and `if`/`else`.
- `c8` read from a string index is not `i32`: use `i32(argv[1][0])` or compare
  with `c8('x')`.

## `@c_include` path rule

From `cgen.rs`: an entry that starts with `./` or `../` is emitted as
`#include "entry"` (quote include: searched from the folder of the generated
`.c` file first). Every other entry is emitted as `#include <entry>` (angle
include: system headers and compiler include paths, **not** the source
folder). rXPP writes the generated C next to the root `.xpp` file it was
given. So a custom header must be written relative to the generated C file:
`@c_include: ["./print_c.h"];` when the header sits next to the C file, or
`@c_include: ["../include/print_c.h"];` for a parent folder. A plain
`"print_c.h"` is emitted as `<print_c.h>` and fails.

Example `include/print.xpp` declaration that works in rXPP today:

```xpp
@c_include: ["./print_c.h"];

module libAether::v0::print {
    pub extern("C") {
        void print(c8* fmt, ...);
    };
};
```

The header defines `void print(char* fmt, ...)` (C `va_list` + `vprintf`).
Catpp's `AetherC` should emit the `print` helper itself and the interpreter
should call its own C hook, so user programs do not need the header path.

## `operator.` and `operator->`

Cat++ v0 supports both operators in AetherC and the interpreter, following the
X++ theory. There is no remaining rXPP gap for the core feature: rXPP already
uses ordinary methods with a pointer `this`, so `T& operator.(c8* name)` and
`T* operator->()` work as normal method declarations in both structs and
extensions. Cat++ adds shared compile-time checking (`E4007`) and backend
lowering/interpretation. Runtime reflection can be an ordinary
`extend Type by runtime` extension with an `operator.` method; it needs no
stdlib or compiler privilege.

Chosen where the theory leaves room: `operator.` returns a reference to a
storage cell (enabling reads, writes, method calls and chains); `operator->`
accepts intermediate reference or value results; and extensions use the normal
`define:` sections and `extend Type by Ext;` binding.

## Remaining gaps (not fixed; record for later)

- `sizeof`/`alignof` are runtime expressions only. They are not yet valid in
  comptime value arguments (`f<sizeof(u32)>()`) or other comptime constant
  contexts.
- The automatic free of anonymous `{ ptr, usize }` values is unsound for
  aliases (see above). Fix later in rXPP or avoid anonymous pointer/count
  views in Catpp code.
- A `sizeof` of a function or member-pointer type was not tested; it lowers to
  the C typedef size, which may not be meaningful.
- Module items already recorded by the module work: `@static_root` on a
  nested module is only rejected when that module is loaded; an explicit
  top-level module with the same stem as an included file does not merge.

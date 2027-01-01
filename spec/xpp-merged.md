# X++ amended specification audit annex

Audit date: 2026-12-31. Base commit: `d4e881c` (amendment 001 is in `e98f2e5`).
Target documents: `spec/xpp.md`, `spec/xpp-amendments.md`, and every file under
`spec/amendments/`. Precedence applied: `spec/cli.md` (chapter 20), then the
amendments, then `spec/xpp.md`, then older topic files only where the above are
silent.

This is a report only. No compiler, test, or specification file other than this
annex was changed.

## Method and limits

I read `spec/xpp.md`, `spec/xpp-amendments.md`, and
`spec/amendments/amendment-001-project-files-and-libraries.md` whole. I checked
implementation claims against source files and existing tests named in each
row. I also ran five small probes with the current `build/catpp.exe`: `if (7)`,
a safe raw-pointer dereference, a safe write to a mutable global, a method
declared inside a struct, and `catpp` with no arguments. I did not re-run the
full gate suite for this report; the last recorded gate on `e98f2e5` was green
(suite 1111, amendment 38, project 93, step3 66, negative 13, examples 46,
demos 20/20, LSP, api_selftest, selfhost identical).

## Verdict counts

| Verdict | Rows |
|---|---:|
| Implemented | 104 |
| Partially implemented | 35 |
| Missing | 42 |
| Disagrees with the spec | 9 |
| **Total** | **188** |

## 1. Introduction

| Statement | Verdict | Evidence |
|---|---|---|
| X++ is described as C++ grammar with Rust-style features and opt-in safety. | Partially implemented | The parser and backends implement many C++-like and safety features (suite of 1111 tests at `e98f2e5`), but the gaps in chapters 5-16 below show the target language is not complete. |

## 2. Lexical structure

| Statement | Verdict | Evidence |
|---|---|---|
| Source files use `.xpp`; line comments `//` work; `..` lexes as a token. | Implemented | `code/v0/shared/lexer.xpp:345` emits `TokenKind::DotDot`; `tests/token_dump`, `tests/error_invalid_char`. |
| Consecutive single-line string literals join into one literal **(planned)**. | Implemented | The parser joins adjacent `String` tokens into one decoded literal (`code/v0/shared/parser/exprs.xpp`); tested by `tests/adjacent_string_join_i` and `_c`. |
| Keywords are versioned per module through `@xpp_std`; newer keywords are identifiers in old modules and comptime-emitted code follows its landing module; nested modules inherit the version. | Missing | `token_is_keyword` and `token_is_type_keyword` use one global word list (`code/v0/shared/token.xpp:165-226`). `@xpp_std` is only accepted or ignored as project metadata (`code/v0/shared/parser/items.xpp:414`, `code/v0/api/api/environment.xpp:1713-1716`); no version gate exists. |
| A valid file ends in `}` (namespace) or `;`. | Implemented | Parser completion and semicolon diagnostics: `tests/error_missing_semi`, `tests/error_unexpected_token`, `code/v0/shared/parser/core.xpp:448`. |
| Every file produces an implicit file-module token and the parser decides the root or `@static_root` module. | Implemented | `tests/static_root_ok`, `static_root_wrong_path`, `static_root_nested_err`; `code/v0/shared/parser/exprs.xpp:999-1025`, `core.xpp:479-480`. |

## 3. Types

### 3.1 Primitive types

| Statement | Verdict | Evidence |
|---|---|---|
| The primitive list is `u8 u16 u32 u64 usize`, `i8 i16 i32 i64 isize`, `f32 f64`, `c8 c16 c32`, `bool`, `void`; `int`, `float`, `double`, `char` are not language types. | Implemented | `code/v0/shared/token.xpp` lists all primitive types and maps `c16` to `uint16_t`; parser, compiler, prover, workspace layout, interpreter, IR (`TK_C16`) and AetherC handle `c16`. Tests: `tests/c16_primitive_i`, `c16_primitive_c`, `c16_primitive_aetherc`; existing tests `tests/narrow_int_arith_*`, `tests/u64_compare_*` cover the other primitives. |
| A `c8` is one UTF-8 code unit (one byte) and is never compressed or packed into a wider value. | Implemented | Amendment 015 settles the row: `c8` maps to a one-byte C `char` (`code/v0/shared/token.xpp`, `code/v0/ir/cgen.xpp:prim_name`) and `TK_C8` has size 1 (`code/v0/ir/lower/expr_lower.xpp:3686`); existing `c8`/`c16_primitive_*` tests cover the width. |
| `using str = c8[];`, `using ascii = str where(...)`, `"text"utf8`/`"text"ascii` suffixes with a compile error for non-ASCII, and `bytes()`/`points()`/`graphemes()`/`utf8_len()` methods implement amendment 015. | Implemented | Standard aliases are in `libs/libAether/0.4.0/TL/String.xpp`; literal suffixes are parsed and non-ASCII `ascii` literals report E4052 (`code/v0/shared/parser/exprs.xpp`, `code/v0/compiler/process/operators.xpp`; `tests/string_suffix_*`, `string_ascii_err_i`). `bytes()`, `points()`, `graphemes()` and `utf8_len()` work in the interpreter (`code/v0/interpreter/interp/runtime.xpp`), in IR lowering (`code/v0/ir/lower/expr_lower.xpp`), and in direct AetherC (`code/v0/generators/aetherc/generator.xpp`). Full grapheme clustering is shared by the C helpers (`include/csupport/strings.h`, `libs/libAether/0.4.0/csupport/strings.h`) and the interpreter. Tests: `tests/string_methods_i`, `_c`, `_aetherc`. |

### 3.2 Inference

| Statement | Verdict | Evidence |
|---|---|---|
| `let` works like C++ `auto`; other declarations are `type name = value;`. | Implemented | `code/v0/compiler/process/globals.xpp:39-65`, `operators.xpp:1200-1222`; tests `ct_let_global_*`, `ct_let_return_*`, `let_no_init_ok_*`. |
| Integer types are inferred from usage; with no width use `i32` or wider (amendment overrides the old smallest-fitting rule). | Disagrees | `let_int_type` still returns `u8`/`u16`/`u32` as the smallest fitting type (`code/v0/compiler/process/globals.xpp:29-37`); `tests/let_smallest_wrap_i` and `_c` assert `let x = 255; let y = x + 1;` wraps at 8 bits. The amended rule would make this `i32` and not wrap. |
| A literal next to a typed operand takes that type. | Implemented | Typed literal handling and overload selection in `code/v0/compiler/process/operators.xpp:1600-1700`; tests `interp_overload_width`, `u64_compare_*`, `ct_typeof_literals_*`. |
| `null`, `true`, and `false` are literals. | Implemented | `code/v0/shared/parser/exprs.xpp:150-245`; tests `w13_nullptr_*`, `let_no_init_ok_*`, `ternary_*`. |
| In a return statement, `Value(x)` and `Error(e)` may be written for `Result<T, E>::Value(x)` and `Result<T, E>::Error(e)`. | Implemented | Amendment 005 names `Value`/`Error`; the operator pass rewrites bare calls in `Result` returns (`code/v0/compiler/process/operators.xpp`), tested by `tests/result_shorthand_i`. |
| Type-inferred braced initialisation `Foo foo = { .a = 1 };` works. | Implemented | `parse_contextual_struct_init` in `code/v0/shared/parser/stmts.xpp` handles local and global declarations (`parser/items.xpp`); tested by `tests/type_inferred_braced_init_i`, `_c`, and `_aetherc`. |

### 3.3 Conversions

| Statement | Verdict | Evidence |
|---|---|---|
| Conversions use `MyType(value)` or `(MyType)value`. | Implemented | Conversion parsing in `code/v0/shared/parser/exprs.xpp`; tests `conv_implicit_*`, `conv_explicit_*`, `conv_safe_explicit_*`. |
| Numeric casts are checked: constants that do not fit fail, runtime values that do not fit trap, and truncating/`Result`-returning forms exist. | Implemented | Amendment 016 spells `T(x)` checked, `T(x)!` truncating, and `T(x)?` as `Result<T, CastError>`; the parser rewrites primitive functional casts and suffixes (`code/v0/shared/parser/exprs.xpp`), the operator pass rejects out-of-range constants, and the interpreter, IR-to-C and AetherC check and trap out-of-range casts. `CastError` is in `libs/libAether/0.4.0/TL/Result.xpp`; tested by `tests/checked_cast_*`. The `?` Result form lowers through helper functions in the interpreter, IR-to-C and AetherC (`tests/checked_cast_result_i`, `_c`, `_aetherc`). Float-to-integer casts round to nearest in checked form, truncate toward zero in `!` form, and trap or return `Error` on NaN and out-of-range values (`code/v0/interpreter/interp/runtime.xpp`, `code/v0/ir/cgen.xpp`, `code/v0/generators/aetherc/generator.xpp`, `libs/libAether/0.4.0/TL/Result.xpp`; tests `checked_cast_float_{i,c,aetherc}`, `checked_cast_float_trap_{i,c,aetherc}`, `checked_cast_float_nan_{i,c,aetherc}`). |
| Implicit conversions loosen to C rules outside `safe` and stay strict inside it **(planned)**. | Implemented | Implemented ahead of the planned label: `tests/conv_c_rules_ok_*`, `conv_implicit_*`, `conv_unmarked_warn_*`, `conv_safe_implicit_err_*`; operators in `code/v0/compiler/process/operators.xpp`. |

### 3.4 Values, pointers, and references

| Statement | Verdict | Evidence |
|---|---|---|
| A value is the only owning kind and destroys on scope exit; pointers and references behave like C++; `const` and `static` behave like C++. | Partially implemented | Values and destructors are covered by `tests/dtor_*`, pointers/references by `run_pointers_refs` and `run_operator_index_ref`; `const`/`static` parsing exists, but reference lifetime and ownership rules are incomplete in chapter 11 (no borrow/lifetime analysis). |

### 3.5 Aliases, distinct, and constrained types

| Statement | Verdict | Evidence |
|---|---|---|
| `using Byte = u8;` creates an alias. | Implemented | `parse_using` in `code/v0/shared/parser/stmts.xpp` parses `using Name = Type;`; alias resolution in IR `collect_lower.xpp`, interpreter `type_base`, and AetherC `AliasT`; tested by `tests/using_alias_type_i`, `_c`, `_aetherc` (plus namespace imports `tests/interp_u_using`, `tests/trait_file_using_*`). |
| `using PlayerID = u8 {};` and `using Month = u8 where(u8 val) { ... };` create distinct/constrained types; braces or `where` make a distinct type even with equal conditions. | Implemented | Parser accepts braces and `where(...)` with invariant clauses (`code/v0/shared/parser/stmts.xpp`); nominal rejection of implicit distinct-to-distinct conversions is enforced in shared processing (`operators.xpp`, `program.xpp`); `where` invariants run on construction and assignment in interpreter, IR and AetherC; tested by `tests/distinct_using_i`, `_c`, `_aetherc`, `tests/distinct_using_implicit_err_*`, `tests/distinct_using_where_fail_*`, and `tests/distinct_using_assign_fail_*`. |

### 3.6 Arrays and tuples

| Statement | Verdict | Evidence |
|---|---|---|
| `T[]` is a view, `T[N]` owns elements, and tuple literals/unnamed fields use `{ ... }` with fields named on use. | Implemented | Parser types in `code/v0/shared/parser/types.xpp`; array tests `run_array`, `checked_index_*`; tuple example `examples/tuple_basic` and IR tests `tests/ir_step3_places_c`. |
| Brace destructuring of a returned tuple, `{ u32* data, usize length } = parts(arr);`, works. | Implemented | `parse_tuple_destructure` desugars `{ Type name, ... } = expr;` into a hidden temporary and typed members; `parse_agg_function` treats unnamed aggregate fields (`{ T*, usize }`) as tuple return types; tested by `tests/tuple_destructure_return_i`, `_c`, `_aetherc`; existing tuple reads use `examples/tuple_basic`. |

### 3.7 Function and lambda types

| Statement | Verdict | Evidence |
|---|---|---|
| `u32(u32)` is a function pointer, `u32{u32}` is a lambda with captures, and there are no anonymous types. | Implemented | Function pointer and signature aliases are implemented (`tests/run_fnptr`, `demo11_*`, `code/v0/shared/parser/items.xpp:299-330`); lambda values use call syntax and captures (`tests/run_lambda_ok`, `run_lambda_interp`). The `u32{u32}` brace type suffix lowers through the generic closure ABI in the interpreter, IR-to-C and direct AetherC for explicit closure locals, copies, parameters and return types, including capturing and captureless closures (`tests/closure_brace_type_i`, `_c`, `_aetherc`, `tests/closure_brace_type_abi_i`, `_c`, `_aetherc`); the parser guard keeps brace type declarations distinct from block-trait applications. |

## 4. Declarations

| Statement | Verdict | Evidence |
|---|---|---|
| Declarations follow C++ (`type name;`, initialisers, function bodies); there is no `fn` keyword. | Implemented | Parser items in `code/v0/shared/parser/items.xpp`; `frontend_selftest` and the full suite. |
| Every statement and declaration ends in `;` with the named exceptions. | Implemented | `tests/error_missing_semi`, `tests/error_invalid_decl`; parser recovery in `code/v0/shared/parser/core.xpp` and `items.xpp`. |
| Functions must have a body; there are no prototypes/forward declarations; declaration order does not matter. | Implemented | `tests/w13_hoist_fwd_*`, `w13_hoist_order_*`, `error_predecl_no_extern`, `interp_extension_require_missing`; `code/v0/shared/parser/items.xpp:1377-1385`. |
| Bodyless declarations exist only in extension `required` blocks and `extern("C")` predeclarations. | Implemented | Same tests as the previous row; `items.xpp:1390-1447`. |
| A trailing identifier after a function body names its function-pointer type. | Implemented | Signature alias parsing in `code/v0/shared/parser/items.xpp:299-330`; `tests/demo11_*`, `run_fnptr`. |
| `u32 x(42);` is invalid; write `u32 x = u32(42);`. | Implemented | Function declaration parsing requires a body or `;` after `)` (`items.xpp:335`); `tests/error_invalid_decl`. |

## 5. Structured types

### 5.1 struct and class

| Statement | Verdict | Evidence |
|---|---|---|
| `struct` members are public by default and `class` members are private by default. | Implemented | `tests/proc_field_priv_denied`, `proc_field_priv_allowed`, `proc_field_priv_same_module`, `proc_method_priv_*`; `code/v0/compiler/process/mono.xpp:335-424`. |
| A function defined inside a struct produces a warning. | Implemented | Warning `W1005` (`code/v0/shared/token.xpp`, `code/v0/compiler/process/operators.xpp`) skips constructors, destructors, copy constructors, and operators, and warns for ordinary methods; tested by `tests/struct_method_warn_i` and `tests/struct_method_warn_exempt_i`. |
| Methods use `.` on values and `->` on pointers; `this` is a pointer; `operator->` may be overloaded. | Implemented | `tests/run_struct_method`, `run_operator_ops`, `interp_operator_ops`, `run_pointers_refs`. |
| `using this;` as the first statement makes bare names refer to members; elsewhere it is an error. | Implemented | Placement is checked in `code/v0/compiler/process/operators.xpp`: only a method's first statement (after contract clauses) is allowed; tested by `tests/using_this_top_err_i`, `tests/using_this_after_err_i`, and existing method tests. |
| `public:`/`private:` labels and `public: { ... }` last until the next label; `pub` marks one item and beats a block; there is no `priv`. | Implemented | `tests/block_trait_public_*`, `proc_field_priv_*`, `proc_method_priv_*`; parser and symbol collection in `items.xpp`/`program.xpp`. |

### 5.2 Construction, destruction, copy, and move

| Statement | Verdict | Evidence |
|---|---|---|
| Construct with `Handle h = Handle(...);`; direct initialisation `Foo f = Foo { .a = 42 };` works for structs and primitives. | Implemented | `tests/ct_type_required_*`, `run_generic_struct`, `copy_ctor_basic_*`, `enum_*`; parser `items.xpp` constructor handling. |
| Braced constructor with self-initialisation `u32 x = u32{ .a = 1; .b = 2 };` is **(planned)**. | Open with owner | Planned in the specification; no parser rule or test found. Moved to Open with owner item 12 because the example uses a primitive type with named fields and semicolon separators. |
| Destructors run at scope exit in reverse order of initialisation. | Implemented | `tests/dtor_return_*`, `dtor_break_*`, `dtor_continue_*`, `dtor_fallthrough_*`, `dtor_trap_*`, `dtor_global_order_*`, `dtor_contract_*`. |
| `Foo(const Foo& other)` defines `copy(x)`; copying follows the amendment (implicit outside `safe`, explicit `copy`/`move` in `safe`). | Implemented | `tests/copy_ctor_basic_*`, `copy_ctor_assign_*`, `copy_ctor_copyable_err_*`, `copy_ctor_missing_err_*`, `ownership_move_ref_*`; copy checks at `code/v0/compiler/process/operators.xpp:543-627`. |
| `move(x)` is bitwise and cannot be overridden; a type with a destructor must declare `Moveable` to move. | Implemented | `tests/ownership_move_ref_*`, `ownership_moveable_required_err_*`; checks at `operators.xpp:663-794`. |
| Amendment 017: a `T&&` parameter owns its argument, the call site must write `move(x)`, the argument is dead until reassigned, pointers/references are rejected, and destructor types need `Moveable`; overload choice between `T&`, `const T&` and `T&&` is **(open)**. | Implemented | Parser records `&&` parameters (`code/v0/shared/parser/items.xpp`); analyzer enforces `move(...)`, marks the argument moved, rejects plain lvalues, pointer/reference arguments, and moves of non-`Moveable` destructor types (`code/v0/compiler/process/operators.xpp`); parameters lower as owning values in interpreter, IR and AetherC (`tests/rref_pass_i`, `_c`, `_aetherc`, `rref_plain_err_i`, `rref_use_after_err_i`, `rref_moveable_err_i`, `rref_ref_err_i`). Overload selection remains open. |
| A type with no members and only plainly copyable fields copies freely. | Implemented | `tests/copy_ctor_parity_*`, `copy_ctor_copyable_err_*`; `type_is_copyable` in `operators.xpp:473-482`. |

### 5.3 Enums

| Statement | Verdict | Evidence |
|---|---|---|
| `enum`, `enum struct`, and `enum class` forms exist; `enum class` variants are classes sharing an interface and shared members/overrides work. | Implemented | `tests/interp_enum_struct`, `run_enum_struct`, `enum_shared_*`, `enum_override_err_i`, `ir_step10_enum_unchecked`, `apex_enum_*`. |
| Plain enum values count upwards; `E::A` is the integer value and `E::A()` is invalid. | Implemented | Parser and tag checks in `code/v0/shared/parser/items.xpp`/`compiler/process`; `tests/enum_tag_*`, `enum_eq_tag_value_*`. |
| Tagged variants are types; variants convert to integers where needed, compare directly, and construct with `R::B { .a = 1 }`, `R::A`, or `K::B(args)`. | Implemented | `tests/interp_enum_struct`, `run_enum_struct`, `enum_eq_tag_value_*`, `arr_init_convert_*`; enum parsing in `code/v0/shared/parser/items.xpp`. |

### 5.4 Matching

| Statement | Verdict | Evidence |
|---|---|---|
| Inside a switch case the value is known to be that variant; `value as Enum::Variant` gives the variant interface. | Implemented | `tests/interp_enum_struct`, `run_enum_struct`, `ast_generic_enum_struct`; parser/analyzer variant handling in `program.xpp`/`mono.xpp`. |
| Comparing variants while ignoring payload uses the right-hand side of `==`. | Implemented | `tests/enum_eq_tag_value_*`. |
| There is no payload binding; an optional `Some(v):` form is **(open)**. | Missing | Open in the specification; parser has no payload-binding rule and no test exists. |

### 5.5 Optional members and unions

| Statement | Verdict | Evidence |
|---|---|---|
| `type name?;` optional members and discriminated unions selected by a member value are **(open)**. | Missing | Open in the specification; no implementation or test found. |

## 6. Extensions and generics

### 6.1 Extensions

| Statement | Verdict | Evidence |
|---|---|---|
| `extension Name { ... };` defines functions/checks; block traits `required`, `defined`, `provided`, `public` work without colons and end with `;`. | Implemented | `tests/extension_block_traits_*`, `proc_ext_ok`, `proc_ext_missing_req`, `proc_ext_define_collision`, `trait_info_*`, `trait_stack_order_*`. |
| `extend Foo by Bar;` applies `Bar` to `Foo`, never creates a type, and order does not matter; template parameters are deduced. | Implemented | `tests/run_extension`, `run_generic_ext`, `gen_u_shared_ext_*`, `proc_ext_unknown_ext`, `proc_ext_unknown_target`; `code/v0/compiler/process/mono.xpp:780-834`. |
| There is no explicit conformance declaration; a requirement is met by the same or implicitly equivalent signature. | Implemented | `tests/proc_ext_ok`, `proc_ext_missing_req`, `interp_extension_require_missing`; extension checking in `mono.xpp`/`comptime.xpp`. |
| Amendment 018: a `required` block may require a constructor written `Self(params);`; a constructor in the type or provided by another extension satisfies it, a missing one fails like a missing required method, a bodied required constructor is an error, and the check applies to `extend Foo by Bar;` and bounds `<T: Bar>`. | Implemented | Parser in `code/v0/shared/parser/items.xpp` (payload 6/7/8, E2006 on a required body); extension checks in `mono.xpp`, IR `collect_lower.xpp`/`type_place_lower.xpp`, interpreter `runtime.xpp`, and AetherC `generator.xpp`; bound check in `comptime.xpp`/`expr_lower.xpp`; tested by `tests/req_ctor_extend_*`, `req_ctor_missing_*`, `req_ctor_body_err_i`, `req_ctor_provider_*`, `req_ctor_bound_*`. |
| Extensions may extend extensions and carry functions only. | Open with owner | Extension bodies are parsed as functions (`code/v0/shared/parser/items.xpp`), but the syntax and inheritance rules for an extension extending another extension are not defined. Moved to Open with owner item 13. |
| A member defined twice by different extensions is an error that may be demoted to let one overwrite; extension members cannot be overloaded. | Implemented | `tests/proc_ext_define_collision`, `trait_reject_*`, `trait_rewrite_*`; collision checks in `comptime.xpp`. |
| An extension is visible separately from the type it extends. | Implemented | `tests/run_operator_ext`, `interp_operator_ext`, `trait_file_using_*`; symbol/extension collection in `program.xpp`. |

### 6.2 Dynamic dispatch

| Statement | Verdict | Evidence |
|---|---|---|
| `Bar*` where `Bar` is an extension is a data pointer plus a vtable built at conversion. | Missing | No vtable data structure, conversion lowering, or test found in `code/v0`; extension pointers are not implemented. |
| Object-embedded vtables with `extends` are **(planned)**; partial types for open-set polymorphism (`Component*`) are **(open)**. | Missing | Planned/open in the specification; no implementation or test found. |

### 6.3 Templates and bounds

| Statement | Verdict | Evidence |
|---|---|---|
| Templates use `name<...>` only; `type` is a type expression; there is no `template` keyword. | Implemented | `code/v0/shared/parser/types.xpp`, `mono.xpp`, `tests/demo14_*`, `run_generic_struct`, `run_generic_overload`; no `template` grammar rule found. |
| Bounds are extensions; `<T: Ordered + Other>` requires both, identical requirements merge, conflicts are errors, and `+`/`|` precedence works. | Implemented | `tests/run_generic_composite_bounds_*`, `safe_generic_alt_err_*`, `safe_generic_bound_parens_err_*`, `trait_angle_*`; bound parsing in `comptime.xpp:1077` and `operators.xpp`. |
| `Self` names the implementing type. | Implemented | Parser type/expression substitution in `code/v0/shared/parser/core.xpp` (`subst_self` in `mk_node`) and `items.xpp` (`self_type_name`, `parse_struct`, `parse_enum`) replaces `Self` with the enclosing struct/class name and its generic arguments; tested by `tests/self_type_i`, `tests/self_type_c`, and `tests/self_type_aetherc`. |
| Value conditions use `where` with a comptime `bool`. | Implemented | `parse_where_clause` (`code/v0/shared/parser/items.xpp:244-278`) and `mono_where_false`/`where_eval_text` (`code/v0/compiler/process/comptime.xpp:189-311`) gate generic methods and functions by condition, skip body checks for absent members, and select instantiations; tested by `tests/cond_member_i`, `_c`, and `tests/where_function_i`, `_c`, `_aetherc`. |
| Generics in `safe` code are checked before instantiation. | Implemented | `tests/safe_generic_bound_member_err_*`, `safe_generic_cond_err_*`, `safe_generic_if_comptime_err_*`, `safe_template_cond_err_*`; checks in `comptime.xpp:1664-1732` and `operators.xpp`. |

### 6.4 Type functions

| Statement | Verdict | Evidence |
|---|---|---|
| `comptime type` functions return types, are PascalCase, work in type positions without `()`, may appear in `required`, and later signatures can use their name. | Implemented | `tests/ct_type_return_*`, `ct_type_field_*`, `ct_type_required_*`, `ct_type_legacy_*`; `code/v0/compiler/process/comptime.xpp:2951-2987`. |

## 7. Functions and lambdas

### 7.1 Functions

| Statement | Verdict | Evidence |
|---|---|---|
| Functions are C++ style and may be overloaded. | Implemented | `tests/interp_overload_by_type`, `interp_overload_width`, `run_generic_overload`, `interp_operator_overload`; overload resolution in `operators.xpp:1612-1760`. |
| `lax` and `comptime` precede a function; `safe` follows the parameter list. | Implemented | Parser in `code/v0/shared/parser/items.xpp:1660-1680`; `tests/safe_function_*`, `safe_class_*`, `ct_comptime_*`. |
| `main` is the entry function; its supported signatures are enforced. | Implemented | `tests/main_sig_bad_params`, `main_sig_bad_params_three`, `main_sig_bad_return`, `main_sig_bad_argv`, `run_args*`; checks in `mono.xpp:1076-1114`. |
| Default values are allowed on comptime parameters only, reading earlier parameters. | Missing | No default-parameter parsing or tests found in `code/v0/shared/parser/items.xpp`. |
| `prepend x by {...};` and `append x by {...};` are **(speculative)**. | Open with owner | Speculative in the specification; no parser rule or test found. Moved to Open with owner item 14 to decide whether this belongs in v0. |

### 7.2 Lambdas

| Statement | Verdict | Evidence |
|---|---|---|
| `[b]` copies a capture, `[&k]` captures a reference, `[move(s)]` takes ownership; no capture list means no captures. | Implemented | Parser accepts `[name]`, `[&name]`, and `[move(name)]` (`code/v0/shared/parser/exprs.xpp`); move captures mark the source moved and require `Moveable` for destructor types (`code/v0/compiler/process/operators.xpp`), and lower as moves in IR, interpreter, and AetherC (`code/v0/ir/lower/expr_lower.xpp`, `code/v0/interpreter/interp/runtime.xpp`, `code/v0/generators/aetherc/generator.xpp`); tested by `tests/run_lambda_ok`, `run_lambda_interp`, `tests/lambda_move_capture_i`, `_c`, `_aetherc`, `lambda_move_capture_moveable_err_i`, `lambda_move_capture_use_after_err_i`. |
| A function pointer accepts only lambdas with no runtime captures. | Implemented | `tests/run_lambda_err_capture_fnptr`; capture checks in analyzer. |
| A capturing lambda borrows its captures and never allocates; returning one that needs its own data takes an explicit struct or library box. | Disagrees | `tests/run_lambda_ok` returns a copy-capturing lambda directly from another lambda (`let make = (i32 b) => { return [b](i32 x) => ...; };`) and uses it after; the implementation accepts this without an explicit struct or box. |
| A function receiving a lambda must assume a call may invalidate what it can reach unless a `keeps` clause says otherwise. | Missing | `keeps` clauses are not parsed or implemented (see chapter 13); no invalidation rule exists. |

## 8. Expressions and statements

### 8.1 Evaluation

| Statement | Verdict | Evidence |
|---|---|---|
| Evaluation order is left to right. | Implemented | `tests/eval_order_*`, `eval_order_c`/`eval_order_i`. |
| Integer overflow traps in safe code and wraps outside it (amendment); wrapping function names are **(open)**. | Implemented | `tests/safe_overflow_block_*`, `safe_underflow_block_*`, `safe_wrap_outside_*`; `code/v0/compiler/process/operators.xpp` and backends. |
| There is no implicit truthiness; conditions including the ternary's are `bool`. | Implemented | `if`, `while`, `for`, and ternary conditions require `bool` or a type with `implicit operator bool()` (`try_bool_condition` in `code/v0/compiler/process/operators.xpp`); tested by `tests/cond_bool_if_err_i`, `tests/cond_bool_if_err_c`, `tests/cond_bool_implicit_i`, and `tests/cond_bool_implicit_c`. |

### 8.2 Control flow

| Statement | Verdict | Evidence |
|---|---|---|
| `if`/`else if`/`else`, `for`, `while`, `loop`, `foreach`, `switch`, `goto`, `break`, `continue`, inc/dec, and compound assignment exist; condition parentheses are optional. | Implemented | `tests/break_depth_*`, `goto_label_*`, `goto_case_*`, `foreach_range_*`, `run_operator_unary_compound_*`, `interp_loop`; parser `stmts.xpp`. |
| `break;` leaves the innermost loop/switch and `break(n);` leaves `n` scopes. | Implemented | `tests/break_depth_*`, `foreach_range_*`; `code/v0/shared/parser/stmts.xpp:884-898`. |
| `switch` has no fallthrough and `goto` targets labels, case tags, or `default`. | Implemented | `tests/goto_label_*`, `goto_case_*`, `dtor_fallthrough_*`, `run_enum_struct`; parser `stmts.xpp`. |
| `cond ? a : b` is the ternary; both arms have one type; a bare `x?` forwards an error. | Implemented | `tests/ternary_value_*`, `ternary_arm_type_err_*`, `ternary_precedence_*`, `result_try_semantics_*`. |
| A bare `{ }` block statement is produced only by `else`. | Implemented | Parser block statement rules in `code/v0/shared/parser/stmts.xpp`; no conflicting test found. |

### 8.3 Block values

| Statement | Verdict | Evidence |
|---|---|---|
| `if` yields values as in Rust; `return` inside a used or `discard`-marked block yields the block value, otherwise it applies one level out; `discard` destroys the value at once; a bare `if` needs no `discard`. | Implemented | `tests/block_value_discard_i`, `tests/block_value_discard_c`; parser `stmts.xpp`/`exprs.xpp`, interpreter `runtime.xpp`, IR `stmt_lower.xpp`, AetherC `generator.xpp`. |

### 8.4 Iteration

| Statement | Verdict | Evidence |
|---|---|---|
| `foreach x in y` calls `y.iter()` then `next()` until it returns nothing. | Implemented | `tests/foreach_iter_array_i`, `tests/foreach_iter_array_c`, `tests/foreach_range_*`; array form kept; parser `stmts.xpp`, interpreter `runtime.xpp`, IR `stmt_lower.xpp`, AetherC `generator.xpp`. |
| The iterator holds a reference, so changing the container in the loop is rejected unless proven safe. | Partially implemented | Parser check in `code/v0/shared/parser/stmts.xpp` rejects a direct assignment to a container identifier (or a path rooted at it), increment/decrement of it, and known reallocating method calls (`push`, `pop`, `clear`, `resize`, `reserve`, `shrink_to_fit`, `insert`, `erase`, `remove`, `append`, `extend`, `add`, `emplace`, `push_back`, `pop_back`) inside `foreach x in container`; `tests/foreach_iter_invalidate_err_i` and `_c` check E4053. Assumption: no proof pass exists, so all such direct mutations are rejected; indirect aliases and calls through other references are not checked yet. |
| Generators with `yield` are **(open)**. | Missing | Open in the specification; no `yield` parser rule/implementation found. |

### 8.5 defer

| Statement | Verdict | Evidence |
|---|---|---|
| `defer` runs a block at scope exit, may follow any statement, and after `?` is registered only if the statement succeeded. | Implemented | `tests/defer_rules_i`, `tests/defer_rules_c`; parser `stmts.xpp`, interpreter `runtime.xpp`, IR `stmt_lower.xpp`, AetherC `generator.xpp`. |

## 9. Operators and literals

| Statement | Verdict | Evidence |
|---|---|---|
| Operators are C-like plus `..`, `operator.`, and `operator->`; `%` is modulus. | Implemented | `tests/interp_operator_ops`, `run_operator_ops`, `run_operator_overload`, `run_operator_var_dot`; operator table in `code/v0/shared/parser/items.xpp` and `compiler/process/operators.xpp`. |
| Every C++ operator in X++ can be overloaded, plus `=>` and literal suffixes; which of `<=>`, `.*`, `->*`, comma, postfix `++`/`--`, shifts, `::`, `sizeof`/`alignof`/`typeid` and the four casts exist is **(open)**. | Implemented | Operator overload tests `interp_operator_overload`, `run_operator_chain`, `interp_operator_chain`, `run_operator_ops`, suffix tests `interp_operator_suffix`, `run_operator_suffix`; the open sub-list remains open in the specification. |
| `..` is overloadable and comptime: `0..10` is `u32(0).operator..(10)`, end-exclusive, binding just above assignment. | Missing | No `operator..` implementation, expression-range lowering, or test found; `..` is used only for `foreach` ranges (`stmts.xpp:560-590`) and type packs (`types.xpp:142`). |
| `operator.` is the last fallback when a member is not visible, never hides a member, yields `Var`, and supports planned runtime reflection. | Implemented | Fallback and chaining tests `interp_operator_ops`, `run_operator_ops`, `run_operator_chain`, `interp_operator_var_dot`; runtime reflection itself is planned and not implemented. |
| A literal suffix is an operator named by the suffix, templated on the literal type; built-in suffixes such as `u64` exist. | Implemented | `tests/interp_operator_suffix`, `run_operator_suffix`, `proc_operator_suffix_*`, `interp_operator_literals_b7`; suffix parsing in `code/v0/compiler/process/operators.xpp:104-245`. |

## 10. Error handling

| Statement | Verdict | Evidence |
|---|---|---|
| X++ has no exceptions; errors are values in `Result`, a library `enum struct`; `x?` forwards, `x!` traps, and `x?!` asserts with proof. | Implemented | `tests/result_try_semantics_*`, `result_try_trap_*`, `checked_index_try_*`, `checked_index_proven_*`, `interp_enum_struct`; Result declarations in tests and standard library. |
| The set of errors a function can return is inferred per function. | Missing | No error-set inference pass or syntax found; functions declare explicit `Result<T, E>` types in all tests. |
| Conversion between error types on `?` is **(open)** in the base text, but the amendment requires declared conversion operators and names the target in `safe`. | Implemented | `tests/result_try_no_conversion_err_*`, `result_try_safe_target_err_*`, `result_try_safety_*`; conversion checks in `operators.xpp`/interpreter. |
| Whether `r[i]` on a `Result` errors, traps, or returns a `Result` is **(open)**. | Open with owner | Open in the specification; no dedicated implementation or test found for indexing a `Result` except the checked-array indexing rules. Moved to Open with owner pending the language choice. |
| Amendment callbacks: `x?[a, b]<E>` and `x![a]("reason")` run callbacks left to right on the original error; callback has form `void callback(const E& err)` and lambdas are allowed. | Implemented | Signature checking exists (`code/v0/compiler/process/operators.xpp`); IR lowering handles named functions, capturing closures, and non-capturing lambdas (`code/v0/ir/lower/expr_lower.xpp:5575-5680`), and AetherC handles the same forms; tested by `cb_sig_count_err_*`, `cb_sig_ret_err_*`, `cb_sig_type_err_*`, `safe_callback_*`, `result_try_semantics_i`, `_c`, `_aetherc`, and `result_try_lambda_nocapture_i`, `_c`, `_aetherc`. |

## 11. Ownership and references

### 11.1 Ownership

| Statement | Verdict | Evidence |
|---|---|---|
| Each value has one owner and is destroyed once. | Partially implemented | Destructor tests `dtor_*` and move tests exist, but there is no full ownership analysis; only a local `moved`/`initialized` flag exists (`code/v0/compiler/process/comptime.xpp:2014-2024`, `operators.xpp:3247-3260`). |
| Passing on an owning value in `safe` takes `move(x)` or `copy(x)`. | Implemented | `tests/ownership_safe_move_err_*`, `ownership_safe_calls_err_*`, `ownership_move_ref_*`; call-site checks at `operators.xpp:755-794`. |
| A moved or possibly moved value is dead until assigned again. | Implemented | `tests/ownership_use_after_move_err_*`, `ownership_partial_move_err_*`; `LocalType.moved` in `comptime.xpp:2022`, `operators.xpp:3258`. |
| Moving out through a reference requires a proven refill on every exit, including `?`, before a trap can run destructors. | Missing | No flow-sensitive move-out/refill analysis found; the move tracker only covers locals and `moved` flags. |

### 11.2 References

| Statement | Verdict | Evidence |
|---|---|---|
| Several references may read and write the same value (amendment replaces the Rust-like rule). | Partially implemented | Basic references alias cells (`code/v0/interpreter/interp/runtime.xpp:13`), and tests `run_pointers_refs`, `run_operator_index_ref` pass; there is no proof/check of "unless it cannot be proven harmless". |
| A reference lives until its last use, counting destructors that read it, and must not outlive its target. | Missing | No lifetime or last-use analysis found in `code/v0`; gap audit records no borrow checker. |
| Freeing, moving, reallocating, or changing a variant under a live reference is rejected unless proven harmless. | Missing | No borrow/alias invalidation checker found; no tests for these cases. |
| Separate fields are known distinct; where two indexes or references must differ, it must be proven. | Missing | No alias/disequality proof model found in `prover.xpp` or analyzer. |

### 11.3 Returned references

| Statement | Verdict | Evidence |
|---|---|---|
| The compiler infers which parameters a returned reference may come from and forbids invalidation while the result is live. | Missing | No reference-source inference or lifetime tracking found in `code/v0/compiler/process`. |
| `from(a)` narrows or fixes the source; a bodyless function with no `from` assumes all reference parameters. | Missing | No `from(...)` syntax in `code/v0/shared/parser` or tests. |
| A value holding a reference, including a capturing lambda, counts as a reference. | Missing | No borrow/reference-holding analysis found. |

### 11.4 Heap and raw memory

| Statement | Verdict | Evidence |
|---|---|---|
| `new (ptr) T(x)` constructs in place and `destroy(ptr)` destroys in place; plain assignment into raw memory destroys old contents first. | Missing | No placement-new/destroy implementation or tests found; searches for `destroy`/placement in `code/v0` and `tests` found no language rule. |
| Allocation goes through an `Allocator` extension; owning types such as `Box<T>` are library types; there is no built-in `delete`. | Missing | The standard allocator is `libAether::v0::alloc::Arena` (`include/libAether/v0/alloc.xpp`), not an `Allocator` extension; no library `Box<T>` owning type found (tests define local structs named Box); no `delete` implementation/test found. |
| Pointer syntax and rules, including pointer-to-reference forms and reference fields, are **(open)**. | Missing | Open in the specification; no dedicated implementation or test found beyond basic pointers/references. |

## 12. Safety

| Statement | Verdict | Evidence |
|---|---|---|
| `void f() safe { ... };` and a safe block inside a lax function are supported. | Implemented | `tests/safe_function_*`, `safe_module_*`, `safe_class_*`, `safe_namespace_*`; parser in `items.xpp`/`stmts.xpp`. |
| Safe code calls only safe functions and uses safe types, except inside `lax proof`. | Implemented | `tests/safe_strict_call_err_*`, `safe_strict_field_err_*`, `safe_implicit_err_*`, `env_traits_aetherc`; checks in `operators.xpp`/`mono.xpp`. |
| Raw pointers may be held and compared, not dereferenced, outside `lax proof`. | Disagrees | Probe: `i32 x = 1; i32* p = &x; safe { return *p; };` ran with `run --interp` and exited 1 (program result) with empty stderr; the compiler accepted the safe dereference. No check was found in `operators.xpp`. |
| There are no unsynchronised mutable globals. | Disagrees | Probe: `i32 g = 0; i32 main() { safe { g = 1; }; return g-1; };` ran with `run --interp` and exited 0; no mutable-global safety check was found. |
| Reads require initialisation on every path, indexing is bounds-checked, and a narrowed variant cannot change while relied on. | Partially implemented | Uninitialised reads report `E4037` (`tests/let_uninit_read_err_*`, `w13` tests); indexing uses checked indexing (`tests/checked_index_*`); no variant-narrowing/change check was found in analyzer/backend source. |
| Lax callers must pass valid values; a value moved into safe code must have no leftover pointers to it. | Missing | No pointer-escape or leftover-pointer check found; ownership analysis is limited to local `moved` flags. |
| `safe` and `pub` code is always checked, even if unused. | Implemented | Parser parses whole units eagerly (`code/v0/shared/parser/core.xpp:448`), so unreached code is checked; no lazy skip exists. Tests include safe code in unused functions. |
| `#demote` is not allowed in safe code; `#promote` always is. | Disagrees | `tests/diag_levels_safe_reason_err_*` expects only a missing-reason error (`E4029`) for a safe demotion; source allows demotion with a reason in safe code (`code/v0/compiler/process/prover.xpp:2223-2229`). No rejection for demotion in safe code found. |
| The safety promise is no use-after-free, double free, out-of-bounds access, uninitialised read, or data race (assuming valid lax callers and correct proofs). | Partially implemented | Runtime checks cover overflow, uninitialised local reads, checked indexing, and invariants; no borrow/lifetime/data-race checker exists, so the full promise is not established. |
| `lax proof("reason") { ... }` is allowed in safe code; value clauses stay checked at runtime in release; every use warns/promotes/reports; `xpp-lax-proof` and `xpp-redundant-lax-proof` rules apply. | Implemented | `tests/prove_lax_warn_*`, `prove_lax_demote_*`, `prove_lax_redundant_*`, `lax_proof_block_demote_*`, `lax_proof_module_demote_err_*`, `lax_proof_report_*`, `contract_release_*`; prover `code/v0/compiler/process/prover.xpp:1520-1587,2130-2230`, CLI report `code/v0/cli.xpp:1263-1284`. |

## 13. Contracts and proving

### 13.1 Clause form

| Statement | Verdict | Evidence |
|---|---|---|
| Clauses use `§num type "title": { code };` with a required dotted number, optional title, clauses first in the body. | Disagrees | Parser expects the older form `§id: { start: { ... }; };` / `§id: { end: ... }` / `§id: { err: ... }` (`code/v0/shared/parser/stmts.xpp:204-289`) and `§1: { invariant: { ... } };` for types (`items.xpp:654-726`). It does not parse `§num type "title": { code };`. |
| `start` is true on entry, `end` on return, `inv` for every value; `keeps`/`guards` are compile-time clauses; `#res` is the return value and `#beg(expr)` is the entry value. | Partially implemented | `start`/`end`/`err`/`#res`/`#beg` work in the old syntax (`tests/contract_start_*`, `contract_end_*`, `contract_err_*`, `contract_err_start_copy_*`); `keeps` and `guards` are missing entirely (no parser/source/tests); type `inv` exists only in the old `invariant:` form (`tests/type_invariant_*`). |
| Clause code is forced into a safe block with the highest restrictions. | Partially implemented | Prover/runtime treat clauses as safe (`operators.xpp:845-857`), and contract tests exercise safe checks; the new clause form and full safety restriction set are not present. |

### 13.2 Proving

| Statement | Verdict | Evidence |
|---|---|---|
| Conditions, assignments, and callee clauses give the prover facts; a write through a reference drops facts about everything it might alias. | Partially implemented | Prover facts and callee/modeled arithmetic tests `prove_facts_*`, `prove_keep_*`, `contract_start_call_*`, `contract_err_proved_*`; no alias-fact-dropping logic found in `code/v0/compiler/process/prover.xpp`. |
| In safe code, `end`, `keeps`, and `guards` are proven against the body; `keeps` is inferred and written on public or bodyless interfaces. | Partially implemented | `end`/`err` proving is implemented (`tests/contract_end_fail_*`, `contract_err_proved_*`, `contract_err_unproved_*`); `keeps`/`guards` and keeps inference are missing. |
| Invariants are checked after construction and after each public method that can write, including early returns; private methods may break them temporarily but must restore before `this` reaches outside code; covered fields should be private. | Implemented | `tests/type_invariant_ctor_fail_*`, `type_invariant_method_fail_*`, `type_invariant_enum_*`, `type_invariant_generic_*`, `type_invariant_pass_on_*`, `type_invariant_private_err_*`, `type_invariant_suspend_*`; checks in `mono.xpp`/interpreter/AetherC. |
| How the prover reads invariants is **(open)**. | Missing | Open in the specification; current implementation keeps runtime checks and warns `xpp-unproven-invariant` (`tests/type_invariant_*`). |

## 14. Concurrency

| Statement | Verdict | Evidence |
|---|---|---|
| Threads are strict: many readers or one writer; a thread owns what it receives; borrowing requires a scope that joins first. | Partially implemented | Thread/Mutex/Atomic libraries exist (`include/libAether/async/*.xpp`) and tests `run_thread_*`, `ir_thread_*`, `thread_*` pass; no borrow or strict reader/writer checker and no scoped-thread join rule found in analyzer/backends. |
| Shared mutation goes through `Mutex`, `Atomic`, or a user type proven thread-safe from fields or `guards`; only thread-safe types cross threads. | Partially implemented | `Sendable`/`Shareable` markers and field checks are implemented (`tests/sendable_fields_*`, `shareable_fields_err_*`, `var_sendable_*`); `guarded_by`/`guards` and data-race inference are not implemented. |
| A lambda's type must state thread safety, proven where created; syntax is **(open)**. | Missing | Open in the specification; no syntax or test found. |
| Only sequentially consistent atomics exist; weaker orderings, lock-order declarations, thread creation, and the memory model are **(open)**. | Partially implemented | Default atomics use sequentially consistent operations (`tests/run_thread_atomic_*`, `w15` records); weaker orderings, lock-order clauses, and memory-model rules are missing/open (no syntax or tests). |

## 15. Comptime

### 15.1 Model

| Statement | Verdict | Evidence |
|---|---|---|
| The whole language supports comptime; only trivial expressions evaluate unprompted; a function is forced by marking its declaration `comptime`, never at the call site. | Partially implemented | Explicit `comptime` functions/types/vars, args, return types, and `comptime` members work (`tests/ct_comptime_*`, `ct_type_*`, `ct_let_*`, `ct_local_*`); automatic trivial evaluation and full-language coverage are not separately verified and some constructs are rejected/absent (threads in comptime, `comptime("fn")`, negative layers). |
| Comptime code is compiled and run, not interpreted. | Disagrees | `catpp::Environment::run_comptime_pass` calls `interp::comptime_pass_rt` (`code/v0/api/api/environment.xpp:424-426`), and the interpreter runs comptime with `Interp p` (`code/v0/interpreter/interp/comptime.xpp:674-690`); this is interpretation, not compiled execution. |
| `emit`, the syntax-emitting counterpart of `return`, is **(planned)**. | Implemented | Implemented ahead of the planned label: `tests/ct_emit_loop_*`, `ct_emit_nested_*`, `emit_*`, `apex_a6_macro_*`, `apex_a8_gen_*`; parser/backends support `emit`. |
| Amendment 011: `${ expr }` inside `emit` is a comptime hole that interpolates a value (or type) into the template text; `$$` writes `$`, non-comptime or trapping holes are compile errors at the hole, and holes re-evaluate per execution. | Implemented | `code/v0/interpreter/interp/runtime.xpp` (`ct_expand_emit_record`, `ct_hole_value_text`), `code/v0/interpreter/interp/comptime.xpp` (`ct_subst_macro`, `emit_hole_end`), `code/v0/shared/lexer.xpp`; tests `tests/emit_hole_loop_*`, `emit_hole_concat_*`, `emit_hole_values_*`, `emit_hole_escape_*`, `emit_hole_expr_*`, `emit_hole_not_comptime_*`, `emit_hole_trap_*`. |
| Comptime output goes to compiler output; its failure is a compile error. | Implemented | `tests/ct_printf_*`, `ct_printf_formats_*`, `ct_printf_edges_*`, `emit_err_span`, `ct_agent_e4004`; output handling in `interpreter/interp/runtime.xpp:5505`. |
| Comptime code is arbitrary execution and sees visible constants/arguments, not the whole AST. | Partially implemented | Comptime functions can call runtime helpers and manipulate values (`tests/ct_runtime_callee_*`); `host_lex`, `host_parse`, and APEX AST matching expose tokens/AST fragments (`tests/apex_a8_*`, `apex_a10_units_*`), so the "not whole AST" boundary is broader than the base text and needs a question. |

### 15.2 Layers

| Statement | Verdict | Evidence |
|---|---|---|
| `comptime(-1)` is runtime; `comptime(0)` is layer 1, `comptime(1)` layer 2, bare `comptime` is `comptime(1)`, at most 254 layers. | Disagrees | `parse_ct_layer` accepts only a decimal integer `0..254` and rejects negative, named, and other layer arguments with `E2006` (`code/v0/shared/parser/items.xpp:1583-1614`); `tests/ct_layer_bad_negative_*` expects rejection, while `xpp.md` says `comptime(-1)` is runtime. |
| Layers order execution, not access; calls of one layer run in sequence; within a function, higher layers run first. | Implemented | `tests/ct_layer_demo5_*`, `ct_layer_order_*`, `ct_layer_three_*`, `ct_local_*`; layer ordering in `interpreter/interp/comptime.xpp:601-658,845-957`. |
| Nested comptime calls are temporary sub-roots; a higher layer may call a lower one without cycles but cannot read its values. | Partially implemented | Some nested/ordering tests pass (`ct_layer_*`, `ct_local_nested_blocks_*`), but the read rule is tied to the interpreter's layer checks (`runtime.xpp:8922`) and no independent nested-cycle model was found beyond recursive passes. |
| `comptime("function_name")` orders a function after another within its subtree. | Missing | No named-layer argument is accepted (`parse_ct_layer` rejects names; `tests/ct_layer_bad_name_*`), and no test/code implements string ordering. |
| A comptime variable is visible to its own layer and lower-numbered ones; mutable comptime state requires a container marked with the pass that may mutate it. | Partially implemented | `tests/ct_layer_order_fail`, `ct_layer_max_distinct_*`, `ct_local_shadow_*` cover visibility; no mutable-container marker syntax or test found. |
| Comptime cycles show as recursion exhaustion with a configurable warning. | Partially implemented | Recursion limit tests `recursion_limit_i`, `emit_nested_recursion`; no configurable cycle warning setting found in CLI/options. |

### 15.3 Lax comptime

| Statement | Verdict | Evidence |
|---|---|---|
| Calling a comptime function with runtime arguments is an error unless `lax comptime`; then runtime calls run and constant calls fold at compile time. | Implemented | `tests/demo7_*` (lax comptime fold/runtime), `ct_runtime_callee_*`; parser recognizes `lax comptime` (`code/v0/shared/parser/items.xpp:1669-1670`). |

### 15.4 Queries

| Statement | Verdict | Evidence |
|---|---|---|
| A compiler API answers resolved types, fields, extension members, size, and layout. | Implemented | `api_selftest.sh` passes; `code/v0/api_selftest.xpp`, `Environment` API (`code/v0/api/api/environment.xpp`), workspace lookup/layout (`analysis`/`api/workspace/lookup.xpp:323-393`). |

## 16. Macros and APEX

| Statement | Verdict | Evidence |
|---|---|---|
| Prefer comptime functions; macros are for token text; `my_comptime(:$mySymbol)` passes a whole symbol. | Partially implemented | Comptime functions and macro-style `emit`/APEX token matching work (`tests/ct_emit_*`, `apex_a6_macro_*`); no whole-symbol `:$symbol` parameter parser or test found. |
| Patterns go in, typed bindings become parameters, `quote!` templates go out; raw AST construction is a rare escape hatch; `__str_in`/`__ast_in` are **(speculative)**. | Partially implemented | APEX matches bind slots into `Var` results (`tests/apex_a8_*`, `apex_api_*`, `apex_map_*`); `host_parse`/`host_lex` and pattern AST matching exist; no `quote!` macro/template or speculative auto conversions found. |
| APEX is a PEG-like parsing language/library with generic combinator core, pluggable matchers, context axioms, `<!num:u64>` slots; it lives in its own file in `libAether`; full specification is separate. | Partially implemented | Core APEX language and SAST pipeline are implemented in `include/apex.xpp` and `include/apex/*.xpp`, with extensive tests `apex_a1_c` through `apex_a14_slice2_c`, `apex_api_*`, `apex_map_*`, both backends; the library lives under `include/apex*`, not `include/libAether/`, and the base spec says its full specification is separate (`spec/apex-spec.md`). |

## 17. Modules and projects

### 17.1 Modules and namespaces

| Statement | Verdict | Evidence |
|---|---|---|
| A file is a module; `module name {...};` is opaque and nests; `namespace name {...}` is transparent, merges same names, and contents are public. | Implemented | `tests/xfile_class_method_*`, `export_*`, `interp_multi_file`, `static_root_*`; parser/collector `items.xpp`/`program.xpp`. |
| Identical full paths of types/modules and clashing members in merged namespaces are errors; modules change through `extend`; items are private unless `pub`; `using` makes file-local aliases including comptime constants. | Implemented | `tests/proc_priv_*`, `trait_file_using_*`, `interp_u_using`, `run_extension`, `export_*`; checks in `program.xpp:923-953`, `mono.xpp:335-424`. |

### 17.2 Loading

| Statement | Verdict | Evidence |
|---|---|---|
| `use foo;` registers a module searched in included files on first use; unused `use` loads nothing; no folder layout is imposed. | Partially implemented | No lexer keyword or parser rule for `use foo;` was found in `code/v0/shared/token.xpp` or `code/v0/shared/parser`; file loading is via `@static_include`/library includes (`environment.xpp:1776-1915`), which impose no folder layout. `use` as written is missing. |

### 17.3 Exports

| Statement | Verdict | Evidence |
|---|---|---|
| `export <path>;` re-exports a visible `pub` module/namespace transitively; private items never travel; cycles are allowed; root marking uses `export module myRoot { @static_root: true; };`. | Implemented | `tests/export_reexport_*`, `export_cycle_i`, `export_private_item_err_*`, `export_private_target_err_i`, `export_nonmodule_err_c`, `export_root_missing_c`; parser `items.xpp:1623-1651`, export lookup in `program.xpp:106-180,799-841`. |
| Checker, backends, indexer, and language server agree on the exported view. | Partially implemented | Export tests cover the compiler/backends and LSP tests run (`lsp/tests/run.sh`), but no cross-component export-view conformance test was found; workspace lookup has its own export-prefix path (`code/v0/api/workspace/lookup.xpp:857-870`). |
| Alias form `export a as b;` and exact diagnostics are **(open)**. | Missing | Open in the specification; parser accepts only `export path;` (`items.xpp:1623-1645`). |

### 17.4 Attributes

| Statement | Verdict | Evidence |
|---|---|---|
| `@static_root: true;`, `@static_include: [...]` (literal files, runs first), `@c_include`, `@c_link`, and `@force_parse: true;` work as described. | Implemented | `tests/static_root_*`, `include_*`, `c_include_*`, `c_link_*`, `w13_force_parse_*`; parser `items.xpp:385-470`, loader `environment.xpp:1776-1915`; `@force_parse` validation in `exprs.xpp:1043-1094`. |
| `@include: expr;` takes any comptime list of strings. | Disagrees | The parser explicitly rejects dynamic `@include` as "not part of Catpp v0" (`code/v0/shared/parser/items.xpp:466-470`), with `E2008`. |
| `@xpp_std: 2026;` selects the language version. | Missing | Accepted as an integer attribute (`items.xpp:414`) but ignored; no versioned keyword table or version-dependent parsing exists (see chapter 2). |
| `@generator: ...;` selects the backend. | Open with owner | No module attribute handler for `generator` found; backend selection is internal CLI state (`code/v0/cli.xpp:1359`, `o.generator`), and `AetherLLVM` reports not implemented (`cli.xpp:1360-1361`). Moved to Open with owner item 15 for value syntax and CLI interaction. |
| `@print: "...";` prints during compilation. | Implemented | Parser accepts a string value in `code/v0/shared/parser/items.xpp`; the shared processing pass prints each `@print` value once in source order in `code/v0/compiler/process/program.xpp`; tested by `tests/attr_print_i`, `attr_print_c`, and `attr_print_aetherc`. |
| `@libAether`, `@libAetherCore`, and `@libAetherC` bring in libraries. | Open with owner | No attribute handlers or tests found in `code/v0`; existing code includes `include/libAether/...` by relative paths and uses `@static_include` (`tests/run_lib_aether`, `tests/c_include_path_emit`). Moved to Open with owner item 16 for attribute syntax and library names. |
| Configuration follows the topmost parent or common non-conflicting importers; conflicting core settings fail; auxiliary settings are not inherited; a module without configuration inherits from its parent or importer. | Missing | No configuration-inheritance or conflict-resolution pass found in `code/v0/api/api/environment.xpp` or `compiler/process`; `@force_parse` inheritance is the only related check (`exprs.xpp:1043-1094`). |

### 17.5 Project files

| Statement | Verdict | Evidence |
|---|---|---|
| `lib.xpp` and `app.xpp` mark libraries/applications; `lib.xpp` holds literal metadata, optional code, routing, tasks; `app.xpp` holds literal metadata, optional code, tasks, and `@entry`; `main.xpp` is the default entry convention. | Implemented | Amendment 001 tests `tests/amendment_commands.sh` (38 passed at `e98f2e5`), project tests `tests/project_commands.sh` (93 passed); implementation in `include/csupport/project.h`, `code/v0/api/api/environment.xpp`, parser `items.xpp`; docs `spec/libraries.md`. |
| Without `app.xpp`, an application is built from `main.xpp`; module names `App` and `Aether` are reserved **(planned)**. | Implemented | `tests/amendment_commands.sh`, `tests/project_commands.sh`, `tests/step3_commands.sh` cover `app.xpp`/`main.xpp`/`lib.xpp` resolution; the parser rejects `module App` and `module Aether` with E2005 (`code/v0/shared/parser/items.xpp`), tested by `tests/reserved_module_app_err_i`, `_c`, and `reserved_module_aether_err_i`. |
| A library is a set of modules; a dynamic library is produced through the C-compatible ABI with module attributes and exported symbols marked on symbols. | Open with owner | No dynamic-library build command/attribute or exported-symbol marking found in CLI/project/codegen; only ordinary executable builds and `@c_link` C flags exist (`tests/c_link_*`). Moved to Open with owner item 17 for the ABI and symbol-marking syntax. |

## 18. Compilation and execution

### 18.1 Parsing

| Statement | Verdict | Evidence |
|---|---|---|
| Prescan collects namespaces/top-level symbols, then lazy parsing starts at `main` and parses only what is reached; unreached lax/private code is never parsed; `safe`/`pub` code is always checked; `@force_parse` disables laziness. | Partially implemented | `code/v0/shared/parser/core.xpp:448` parses a whole unit eagerly; no lazy-parse/skip-body pass found in `code/v0/compiler/process`. `@force_parse` is only validated and inherited/checked (`code/v0/shared/parser/exprs.xpp:1043-1094`), not used to switch a lazy parser; tests `w13_force_parse_ok_*`, `w13_force_parse_bad_*`, `w13_force_parse_child_err_*`. |
| Globals are not compile roots; names resolve as in C++ innermost namespace first; using a type pulls in its extensions; comptime cycles are **(open)**. | Implemented | Name resolution and extension lookup in `program.xpp`/`mono.xpp`; tests `xfile_class_method_*`, `run_extension`, `trait_file_using_*`. Comptime cycles remain open in the specification. |

### 18.2 Code generation

| Statement | Verdict | Evidence |
|---|---|---|
| The build goal is a native binary (or WebAssembly); AetherC emits C and compiles with a C compiler; AetherLLVM/AetherWASM are possible future backends; direct assembly is not planned. | Partially implemented | `build.sh` and `tests/*_c` produce native executables through C; default IR-to-C and old direct generator are both present (`code/v0/cli.xpp:2645`, `--use-c` at `cli.xpp:500`); `AetherLLVM` is rejected as not implemented (`cli.xpp:1360-1361`); no WASM/LLVM backend found. |
| `catpp run` interprets by default; release/`--backend c` compile first; a runtime compiler module is **(planned)** with interface **(open)**; JIT is **(open)**. | Implemented for run/interp/backend/release; Missing for runtime compiler/JIT | `tests/run_examples.sh`, `examples/run_all.sh`, `tests/run_*`, `tests/interp_*`, `tests/*_c` pass; CLI option handling `code/v0/cli.xpp:462-500,2645`; no runtime compiler/JIT code found. |

## 19. C interop, low-level features, and libraries

### 19.1 C

| Statement | Verdict | Evidence |
|---|---|---|
| `extern("C")` only disables name mangling; C declarations are typed; `extern("C")` namespace may be omitted; verbatim C is not pasted. | Implemented | `tests/run_extern_c_define`, `interp_extern_c`, `interp_extern_c_namespace`, `extern_c_valid`, `gen_extern_c_symbol`, `dup_extern_ok_*`, `error_extern_legacy`; parser `items.xpp:1390-1447`. |
| C functions come from `libAetherC`, whose namespace may be omitted. | Partially implemented | `extern("C")` declarations resolve against the C runtime and known C symbols (`code/v0/generators/aetherc/generator.xpp:8595-8611`, interpreter `runtime.xpp:5672`); no standalone `libAetherC` package or explicit library import found in `include/`. |
| The Cat++ mangling scheme and C ABI details are **(open)**. | Missing | Open in the specification; no documented mangling scheme/ABI decision found. |
| Full C compatibility waits for the self-hosted compiler. | Partially implemented | `selfhost.sh` stage 2/3 passes and the suite is green at `e98f2e5`; C surface remains limited to typed `extern("C")`, `@c_include`, and `@c_link` (`tests/c_include_*`, `c_link_*`, `extern_c_valid`). |

### 19.2 Hardware and layout

| Statement | Verdict | Evidence |
|---|---|---|
| `volatile_load` and `volatile_store` are functions, not qualifiers. | Implemented | Amendment 019; interpreter `runtime.xpp`, IR lowering `expr_lower.xpp`/`cgen.xpp`, direct AetherC `generator.xpp`; tests `volatile_load_store_i`, `volatile_load_store_c`, `volatile_load_store_aetherc`. |
| Inline assembly is allowed only in lax code on supporting backends. | Open with owner | No inline asm parser/checker/tests found. Moved to Open with owner item 18 for syntax and supported backends. |
| Attributes control C layout, alignment, and packing; a reference to a misaligned packed field is an error in safe code. | Open with owner | `#packed` exists on structs (`code/v0/shared/parser/items.xpp`, IR/AetherC/interpreter layout), but alignment attribute syntax and the safe misaligned-field rule are not defined. Moved to Open with owner item 19. |

### 19.3 Libraries

| Statement | Verdict | Evidence |
|---|---|---|
| `Aether`, `Aether::Core`, `Aether::Generator`, `Aether::Core::Iterator`, `libAetherC` are library names; `sizeof` is a comptime function in `Aether::Core`; `String`/`String::View` live in `libAether::TL`; `libAether` covers HTML, URLs, headers, an HTTP client, and a simple TCP server. | Partially implemented | `include/libAether/TL/String.xpp`, `include/libAether/HTML*`, `include/libAether/Net*`, `include/libAether/async/*` exist and tests `string_class_*`, `html_builder_c`, `html_parser_c`, `net_client_c`, `net_headers_c`, `net_http_c`, `net_socket_c`, `net_url_c` pass; the namespace is `libAether`, not `Aether`; `sizeof`/`alignof` are builtins (`code/v0/shared/parser/exprs.xpp:248`, interpreter `runtime.xpp:4027-4032`), not `Aether::Core` functions; no `Aether::Core::Iterator`/`Aether::Generator` libraries found. |

## 20. Command line and tooling

| Statement | Verdict | Evidence |
|---|---|---|
| Commands exist for project (`new`, `init`, `add`, `remove`, `update`), work (`run`, `build`, `check`, `test`, `bench`, `fmt`, `lint`, `clean`), learn (`explain`, `doc`, `guide`), and tools (`task`, `repl`, `lsp`, `version`, `help`). | Implemented | `code/v0/cli.xpp:145-160,450`; `tests/cli_help/expected/stdout.txt`, `tests/step3_commands.sh` (66 passed), `tests/project_commands.sh` (93 passed), `tests/amendment_commands.sh` (38 passed); `remove`/`update` are explicit stubs (`tests/cli_remove_stub`, `cli_update_stub`) as requested. |
| `catpp` alone prints short help. | Implemented | Probe: `./build/catpp.exe` with no arguments exits 0 and prints 8 lines to stdout, including the synopsis. |
| `catpp main.xpp` and `catpp run` use the interpreter; arguments after `--` go to the program; `run --release` or `--backend c` compiles; `build` produces an executable; `check` reports diagnostics only. | Implemented | `tests/cli_help`, `run_args`, `run_args_str_*`, `tests/run_examples.sh`, `examples/run_all.sh`, `tests/demos.sh`; option handling `code/v0/cli.xpp:486-500,2636-2649`. |
| `run`, `build`, `check`, and `test` use the project `app.xpp`/`lib.xpp`, a named file, or else `main.xpp`; `@entry` and amendment library resolution apply. | Implemented | `tests/amendment_commands.sh`, `tests/project_commands.sh`, `tests/step3_commands.sh`; `spec/cli.md` was updated; implementation `include/csupport/project.h:1316-1410`, `code/v0/cli.xpp` resolver imports. |
| `task <name>` runs a task listed in the project file. | Implemented | `tests/amendment_commands.sh:327-365` runs namespace tasks, rejects non-pub/missing/parameterized tasks; `code/v0/cli.xpp` task command. |
| Options `--release`, `--size`, `--backend c`, `--emit`, `--single`, `--interp`, `--format`, `--jobs`, `--no-cache`, `--report` are present and behave as described. | Implemented | `tests/cli_help/expected/stdout.txt` lists all; `tests/progress_profile.sh`, `tests/step3_commands.sh`, `tests/run_examples.sh`, `tests/amendment_commands.sh`; help implementation `cli.xpp:486-500`. |
| Removed old flags fail without aliases; `--use-c` and `--use-ir` are removed once the IR path is trusted; exit codes stay as agreed. | Implemented (with the agreed `--use-c` exception) | `code/v0/cli.xpp:607-623` rejects old flags/`--use-ir` with replacement text; `cli.xpp:500,640-641` keeps `--use-c` as requested; `tests/usage_unknown_option`, `usage_run_without_generator`, `cli_help`; exit codes verified by `cli_*` and script gates. |
| Rollout steps 1-3 are complete for commands and options that exist. | Implemented | `tests/step3_commands.sh`, `tests/project_commands.sh`, `tests/amendment_commands.sh`, `tests/cli_*`; CLI dispatch at `cli.xpp:2469-2490,2610`. |
| Hints start with `#`; `#promote` raises severity; `#demote` lowers it and needs a reason. | Implemented | `tests/diag_levels_*` cover demote, promote, reasons, unknown levels, safe reason, precedence, inline expression; parser `stmts.xpp:297-389`; prover `prover.xpp:2223-2479`. |
| Convention warnings for Appendix A are **(planned)**; per-module hint configuration is **(open)**. | Open with owner | No convention-warning pass or per-module hint config found; `tests/cli_lint_*` only run ordinary checks. Moved to Open with owner item 20 for the warning set and config syntax. |
| Tests are ordinary functions marked with an attribute and collected by comptime; pure logic may run at comptime, backend/thread/C tests run in the built binary; attribute name is **(open)**. | Open with owner | `catpp test` works with the `#test` item hint (`tests/cli_test_pass`, `cli_test_fail`, `cli_test_none`, `step3_commands.sh`); implementation `code/v0/cli.xpp:2223`; collection is in the CLI/interpreter path rather than a separate comptime test collector. Moved to Open with owner item 21 for the attribute spelling and collection model. |
| `--progress`, `--progress=json`, `--profile`, `--profile=json` report steps/timing to stderr without corrupting agent output; the language server is written in X++. | Implemented | `tests/progress_profile.sh` checks both human/JSON forms, interpreter path, legacy timing, and stderr-only output; `lsp/src/server.xpp` and `lsp/tests/run.sh` pass `lsp features` and `lsp stress`; `lsp/build.sh` builds `build/xpp-lsp.exe`. |

## 21. Implementations

| Statement | Verdict | Evidence |
|---|---|---|
| rXPP is the Rust prototype that transpiles to C; Cat++ is the modular compiler suite written in X++ that replaces rXPP and settles details; its goal is to compile itself. | Implemented for Cat++; Missing for rXPP in this tree | `selfhost.sh` builds stage 2/3 with `build/catpp.exe` and `build/tester.exe`; `code/v0/main.xpp` lists the modular source; stage 2/3 C are identical on the last recorded run (`e98f2e5`). No rXPP source is in this workspace. |
| A new language feature comes with a specification, a small showcase project, and tests in the same change. | Partially implemented | Most implemented features have tests and examples (`examples/run_all.sh` 46 passed; `tests/`), and recent `emit`, type-invariant, lax-proof features have examples (`tests/README.md`); gaps listed above show several specified features have no showcase/tests because they are missing. |

## Appendix A: Style conventions

| Statement | Verdict | Evidence |
|---|---|---|
| Naming, layout, spacing, and doc-comment conventions are recommendations; convention warnings are planned. | Partially implemented | Source generally follows the conventions (for example `code/v0` naming and formatting), but no enforcement or convention-warning pass exists; `tests/cli_lint_*` only run ordinary diagnostics. |

## Appendix B: Open questions

This appendix is a list of open questions, not normative requirements. Its items are carried into the spec questions below and have no separate verdict rows.

## Summary of missing or disagreeing work, largest gap first

1. **Contract clause language and proving model (chapter 13, 15, 12).** The target clause form `§num type "title": { code };`, `keeps`, `guards`, loop `inv`, and the associated proof/inference rules are absent; the implementation uses the older `§id: { start/end/err: {...} };` and `§id: { invariant: ... }` syntax. Contract tests and the prover therefore verify a different language surface than the amended specification.
2. **Ownership, references, and borrow/lifetime checking (chapter 11, 12, 14).** Only local `moved`/`initialized` flags, safe call-site `move`/`&ref` checks, and `Moveable` markers exist. There is no borrow checker, lifetime/last-use analysis, returned-reference source inference, `from(a)`, refill-on-exit analysis, alias invalidation, or data-race/lock-order checking. Safe code also accepts raw-pointer dereference (probe) and mutable-global writes (probe).
3. **Literal typing conflicts with the amendment (chapter 3.2).** `let` inference still chooses the smallest fitting integer type (`u8` for `255`) and existing tests assert wrapping at that width, while the amendment requires `i32` unless usage gives a width or the value needs more.
4. **Missing expression and control-flow features (chapters 8 and 9).** `defer`, block values/`discard`, iterator-based `foreach y.iter()/next()`, overloadable `..` expressions, and the related borrow rules are not implemented.
5. **Module configuration and versioning (chapters 2 and 17.4).** Versioned keywords/`@xpp_std`, dynamic `@include`, `@generator`, `@print`, `@libAether*` attributes, and configuration inheritance/conflict rules are missing or rejected.
6. **Lazy parsing and `@force_parse` semantics (chapter 18.1).** The parser is eager; `@force_parse` only validates its attribute and inheritance, so unreached code is always parsed/checked and laziness cannot be turned off or on.
7. **Comptime execution model and layer forms (chapter 15).** Comptime runs through the interpreter (`environment.xpp:424-426`) instead of compiled code; `comptime(-1)` is rejected instead of runtime; `comptime("function_name")` ordering is rejected; some visibility/cycle-warning rules are partial.
8. **Concurrency guarantees (chapter 14).** Thread/Mutex/Atomic library APIs and `Sendable`/`Shareable` field checks exist, but strict reader/writer rules, scoped-thread borrowing, data-race detection, weaker atomics, lock-order declarations, and lambda thread-safety types are absent or open.
9. **Dynamic dispatch and extension-pointer types (chapter 6.2).** Extension values (`Bar*` with vtable) and partial open-set polymorphism are missing.
10. **Low-level C interop and library naming (chapter 19).** `volatile_load`/`volatile_store`, inline assembly, layout/alignment/packing attributes, placement `new`/`destroy` and an `Allocator` extension/library `Box<T>` are missing; `Aether`/`Aether::Core`/`libAetherC` names and library layout do not match `libAether::*`; `@libAether*` attributes are missing.
11. **Other smaller gaps:** `Err(...)` shorthand, `use foo;`, default comptime parameters, `#demote` in safe code, dynamic libraries, reserved `App`/`Aether` names, and convention warnings.

## Spec questions for the owner

1. **Old vs new clause syntax.** `spec/xpp.md` + `spec/xpp-amendments.md` define `§num type "title": { code };` and `keeps`/`guards`, while `spec/safety-and-contracts.md` still documents `§1: { start: { ... }; };` and `§1: { invariant: { ... } };`. Should the old form be removed, migrated, or both accepted? Which syntax should existing tests keep?
2. **`comptime(-1)` and `comptime("fn")`.** The base text says `comptime(-1)` is runtime and names a string layer form, but earlier owner decisions/tests reject both as `E2006` (`tests/ct_layer_bad_negative_*`, `ct_layer_bad_name_*`). Should the base text be changed or the parser expanded?
3. **Literal typing details.** What exactly counts as "usage gives a width" for `let x = 255;` across assignments, calls, casts, and arithmetic? Should `let x = 255;` always be `i32` until context narrows it, and what happens to existing tests that assert `u8` wrapping?
4. **Comptime execution model.** The specification says comptime code is compiled and run, not interpreted, but the implementation uses the interpreter for comptime. Is the interpreter acceptable for v0, or is compiled comptime required before these features can be called implemented?
5. **Contract proof scope.** How should the prover treat `keeps`, `guards`, and `inv`? In particular, what is the exact `keeps`/`guards` grammar, how are `guards` lock-order clauses bound to lock values, and what facts must be dropped on reference aliasing?
6. **Safe-rule replacements.** Chapter 12 forbids raw-pointer dereference and unsynchronised mutable globals in safe code, but older decisions/tests allow them or do not check them. Are these hard errors now, or deferred until the borrow checker exists? Should `#demote` be forbidden outright in safe code or allowed with a reason?
7. **Route purity.** The amendment requires `route` to be pure and confined to the library folder, but does not define the allowed expression subset or how folder confinement is proven. Is the current small expression subset sufficient, and how should file/network access be rejected?
8. **`use foo;` vs includes.** Chapter 17.2 defines `use foo;`, while current code only has `using` and `@static_include`/library includes. Is `use` required, or should the spec align with `@static_include` and the amendment's library include strings?
9. **Library and backend names.** Chapter 19.3 lists `Aether`, `Aether::Core`, `Aether::Generator`, `Aether::Core::Iterator`, `libAetherC`, but implementation uses `libAether` with `sizeof`/`alignof` builtins. Which names are canonical for v0, and is a compatibility layer required?
10. **Open feature choices.** Should the open items in Appendix B (payload binding, generators, optional-member type, pointer rules, runtime compiler/JIT, per-module config) stay explicitly out of v0, or are any required before the next task?
11. **`@entry` fallback.** When `app.xpp` exists without `@entry` and `main.xpp` is missing, should the CLI error or keep the current compatibility fallback to `app.xpp` itself / `lib.xpp`? (This was also left open after amendment 001.)

## Open with owner

These rows are not implemented yet because the choice needs an owner language decision. They are listed here instead of guessed at.

1. **Literal typing (`let x = 255;`)** — the annex still says Disagrees. The amendment says `i32` unless usage gives a width, but the exact meaning of "usage gives a width" and the migration of existing width-wrapping tests need an owner answer (Spec question 3).
2. **Capturing lambda returned as a value** — the annex says Disagrees. `tests/run_lambda_ok` returns a copy-capturing lambda directly, while the base text requires an explicit struct or library box. The owner must choose whether to reject this code or change the text.
3. **Safe code raw-pointer dereference and mutable globals** — the annex says Disagrees for both rows. Chapter 12 forbids them, but older decisions/tests allow them or do not check them. The owner must say whether they are hard errors now or wait for the borrow checker (Spec question 6).
4. **`#demote` in safe code** — the annex says Disagrees. Chapter 12 forbids it, while an existing test allows it with a reason. The owner must choose the rule (Spec question 6).
5. **Contract clause language and proving** — the annex says Disagrees for the new `§num type "title": { code };` form, and `keeps`/`guards`/loop `inv` need grammar and proof rules. The old `§id: { start/end/err: ... };` form is still implemented; the owner must choose migration or dual support (Spec questions 1 and 5).
6. **Comptime execution model** — the annex says Disagrees because comptime uses the interpreter instead of compiled execution. The owner must accept the interpreter for v0 or require compiled comptime (Spec question 4).
7. **Comptime layer forms** — the annex says Disagrees because `comptime(-1)` is rejected while the base text calls it runtime, and `comptime("function_name")` is not implemented. The owner must change the text or request the parser form (Spec question 2).
8. **Dynamic `@include`** — the annex says Disagrees because the parser rejects it with E2008 while the base text allows any comptime list of strings. This is tied to the include/layout decision (Spec question 8).
9. **`use foo;` modules** — the Partial row depends on the same owner choice between `use` and `@static_include` (Spec question 8).
10. **Open feature choices** — rows already marked open in the annex (payload binding, optional members, pointer-to-reference forms, runtime compiler/JIT, per-module config, lambda thread-safety syntax, generator features) stay open until the owner says whether any are required for v0 (Spec question 10).
11. **`Result` indexing (`r[i]`)** — the annex says indexing a `Result` is open: it could error, trap, or return a `Result`. The owner must choose the rule before it is implemented.
12. **Braced constructor self-initialisation** — the example `u32 x = u32{ .a = 1; .b = 2 };` uses a primitive type with named fields and semicolon separators. Options: (a) drop the planned form and keep only `.field = value` with commas on aggregate types; (b) allow semicolon-separated `.field = value` forms on struct types; (c) allow both separators and define whether primitive types may have named fields.
13. **Extension extending extension** — no syntax is defined. Options: (a) `extension B : A { ... };` refinement; (b) `extend ExtensionA by ExtensionB;`; (c) naming the base in a `required` block. The owner must also say whether inherited requirements/methods are checked and how functions-only is enforced.
14. **`prepend` and `append`** — speculative syntax `prepend x by {...};` / `append x by {...};`. Options: (a) keep out of v0; (b) implement with paste position and no-access rules as written. If implemented, define what `x` may be and how scope is handled.
15. **`@generator` attribute** — value syntax and CLI interaction are open. Options: (a) value is an identifier (`@generator: AetherC;`); (b) value is a string (`@generator: "AetherC";`); (c) support both. Also choose whether an explicit CLI `--backend`/`--use-c` overrides the module setting, how conflicting module settings fail, and whether `run` switches from the interpreter when the attribute is present.
16. **`@libAether`, `@libAetherCore`, `@libAetherC`** — options: (a) bare attributes that map to `@static_include` library strings; (b) attributes with a value or list. The owner must also give the canonical library names (`libAether` vs `Aether`) and define the contents of `libAetherCore` and `libAetherC` (Spec question 9).
17. **Dynamic library ABI** — options for module attribute syntax, exported-symbol marking, build command, and ABI/mangling (Spec question 9 and the C ABI open item). The owner must choose these before implementation.
18. **Inline assembly** — syntax is not defined. Options: (a) `asm("text")` expression/call form; (b) `asm { ... }` block form; (c) another form. Also choose which backends support it and how lax-only checking reports errors.
19. **Alignment and layout attributes** — `#packed` exists already. Options for alignment: (a) item hint `#align(N)`; (b) module/item attribute `@align: N;`; (c) another form. Also define `#packed` versus alignment interaction and whether a misaligned packed-field reference is an error only in `safe` code and with which code.
20. **Convention warnings** — Appendix A lists recommendations. Options: (a) implement warnings for all listed conventions by default; (b) implement a smaller default set. Also choose per-module configuration syntax and how users disable or tune the warnings (Spec question 10).
21. **Test attribute spelling and collection** — current syntax is the `#test` item hint. Options: (a) keep `#test`; (b) rename to `@test`; (c) accept both. Also choose whether collection stays in the CLI/interpreter path or becomes a separate comptime collector.

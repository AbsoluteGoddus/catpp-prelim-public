# Demo gap implementation notes (from rXPP source)
Source: `C:/Users/absol/RustroverProjects/rXPP/src/compiler/{ast.rs,parser.rs,cgen.rs}`,
HEAD `ccfbcbe` (line numbers are for that checkout).
## 1. class, constructor, destructor, `using this;`
Parser (`parse_type_decl_at`, `parse_class_body`, `parse_class_member`,
`parse_method_rest`, parser.rs:1345-1628):
- `struct` defaults to public access, `class` to private. `public:` / `private:`
  labels switch access for the members after them (`access_label`, 1448).
- A member is a destructor (`~Name()`), a constructor (`Name(...)`, also
  `Name<...>()`), a method (`Type name(...)`) or a field (`Type name [= init];`).
- Constructor may have `: field(expr), field(expr)` after `)`, parsed into
  `init_list`. Body block is required, then `;`. Methods/ctors/dtors all end in `;`.
- `using this;` must be the first statement of the method body; anywhere else
  (or in a nested block) is a parse error (`Block::misplaced_using_this`,
  ast.rs:560; `check_using_this`, parser.rs:2476).
C lowering (cgen.rs):
- Layout: plain C struct with fields in declaration order (`emit_struct`,
  4540). Methods are separate functions with receiver pointer first:
  `Ret Q__name(Q* this, params...)` (`method_sig`, 4471). Operator `this` has
  type `Q*`; `this->x` is ordinary pointer member access.
- C names (`method_c_name`, 1021): method `Q__name`, ctor `Q__ctor_<argc>`,
  dtor `Q__dtor`. Overloads in one owner group get `__ov<i>` suffix in source
  order (`prepare_overload_names`, 3891).
- Construction: only as the initializer of a variable declaration/global
  (`ctor_target`, 4839; `decl_lines`, 4727). Emits `Q v;` then
  `Q__ctor_N(&v, args...);`. `Q { .x = ... }` is a plain C compound literal
  (allowed only when the type has no reference fields). An uninitialized local
  or global of class type calls the 0-arg ctor if one exists. A ctor call in
  any other expression position is an error.
- Constructor body: for each `(field, expr)` in `init_list`, in listed order,
  emit `this->field = ...;` before the user body (`emit_body`, 4487). If the
  field type is `T&`, the value comes from `ref_bind_expr` (pointer); else
  `expr_as`.
- Destructors: locals of `Ty::Named(q)` with `dtor_for(q)` are pushed, in
  declaration order, to the current scope's `dtors` list (`decl_lines`, 4815).
  `pop_scope` (4624) emits `Q__dtor(&v);` in reverse order at block exit.
  `return` saves the value in `__ret`, runs all pending dtors innermost-first,
  then returns (`Stmt::Return`, 4955); `break`/`continue` run pending dtors for
  the scopes they leave. `goto` does NOT run destructors. Function parameters
  do not get destructors. Known rXPP limitation: no move/copy ctor, so returning
  or copying a value with a destructor also destroys the original.
- Globals: initialized in dependency order in `__xpp_init_globals`; destroyed
  in reverse init order in `__xpp_destroy_globals` at `main` exit.
- `using this;` is not emitted. It is recorded as `using_this` when the first
  statement is `using this;`: bare field names resolve to `this->field`
  (`path_expr`, 6193) and bare calls resolve to methods of `this_owner()`
  (`call`, 6271).
## 2. enum class
- Syntax: `enum class Name { Variant { <full class body> }; ... };` each variant
  body is parsed like a class body, public by default (`parse_class_variants`,
  parser.rs:1616). Variants are data + methods + ctor + dtor. A variant is named
  `Q::V` in the symbol tree (`owner_field`, `field_access`, cgen.rs:2621-2640).
- Layout: `typedef enum { Q__None, Q__Handle } Q__tag; struct Q { Q__tag tag;
  union { struct { fields... } Handle; ... } data; };` (`emit_struct`, 4540).
  Only variants with fields appear in the union; union members use bare variant names.
- Variant methods: C name is `mangle("Q::V") + "__" + name` =
  `Q__V__name`; receiver type is the OUTER enum `Q*` (`class_of_owner`, 2595;
  `method_sig`, 4471). When emitting a variant method, `narrow` gets
  `("this", "Q::V")`, so a field `counter` is accessed as
  `this->data.Handle.counter`.
- Variant construction: only as the initializer of a variable: `Q v; v.tag =
  Q__V; Q__V__ctor_N(&v, args...);` (`ctor_target`, 4839; `decl_lines`, 4764).
  Empty variant value `Q::None` is `((Q){ .tag = Q__None })` (`path_expr`,
  6250). `Q::V { ... }` is an error for enum class; use a ctor call.
- Destructors: each variant's dtor is `Q__V__dtor(Q* this)`. If any variant has
  a dtor, a dispatcher `Q__dtor(Q* this)` is generated (`run`, 4214):
  `switch (this->tag) { case Q__V: Q__V__dtor(this); break; default: break; }`.
  Locals of type `Q` register `Q__dtor` at scope exit like classes.
- `switch (x)` on an enum struct/class switches on `(x).tag` (or `(x)->tag` for
  a pointer). Inside `Q::V:` the case pushes `narrow(x, "Q::V")`, so `x.field`
  becomes `x.data.V.field` and method calls resolve to the variant's method
  with receiver `&x` (`emit_switch_stmt` / `switch`, 5133-5210).
- Type checking: `Q::V(args)` yields type `Q`; the constructor overload is
  resolved against the variant's ctors (`resolve_ctor`, 3686).
## 3. namespace, foreach, goto in switch
- `namespace a::b { items };` has no C runtime form. Symbol names are qualified
  `a::b::name`; `mangle` replaces `::` with `__` (cgen.rs:1008). Resolution and
  privacy use the normal module rules (`pub` needed to cross).
- `foreach var in iterable { body };` (semicolon after block required):
  - C backend only accepts `forever` ranges `a..b` (`Stmt::Foreach`, 5065).
  - Loop variable type = integer arithmetic result of the two bounds
    (`arith_result(Add, lhs, rhs)`); must be an integer type.
  - Lowering: new scope, declare var in it, emit
    `for (T var = a; var < b; var++) { ... }`; upper bound is exclusive and its
    expression is re-evaluated every iteration in C. Body is its own scope.
  - Outside foreach, `..` is an error (`bin_op`, 1050).
- Switch syntax: `switch v { label: { block }; ... default: { block }; };`
  Every case needs `{ }` and a trailing `;`; `default` is only special at the
  start of a case. No fallthrough: every case body ends with `break;`.
- Switch lowering: `switch (<value or tag>) { case <key>: __case_N: { ... }
  break; default: __case_N: { ... } break; }`. Each case gets a generated label
  `__case_N` after its `case`/`default` label.
- `goto target;`: if `target` is a single identifier matching a source `label
  name:` (parser keyword `label`, emits `name:;`), emit `goto name;`.
  Otherwise compute the key: `Q::V` path -> C enum constant `Q__V`; any other
  expression -> its C text (e.g. `2`). Search enclosing switches innermost
  first for a matching case (`find_case`, 4896) and emit `goto __case_N;`.
  `goto default;` maps to the default case. Missing case is a codegen error.
  No destructor unwinding on goto.
## 4. references `T&`, `const T&`
- Lowering (cgen.rs `Ty::Ref`, `c_of_ty`, 814): `T&` is `T*`, `const T&` is
  `T const*`. Ref fields are pointer struct members. Ref params/returns are C
  pointers. `expr()` (5252) wraps any expression whose type is `Ty::Ref` in
  `(*raw)`, so reads, assignments, compound assignments, member access and
  `&r` all auto-dereference (`&(*r)` == `r`, type is `T*` or `const T*`).
- Binding (`ref_bind_expr`, 5632):
  - null is an error; a reference must have an initializer (`decl_lines`, 4745).
  - from another ref: must have the same base layout; cannot bind a mutable
    `T&` to a `const T&`; returns the ref's pointer value directly (so binding
    to a call that returns a ref does not take `&` of an rvalue).
  - from a value: pointer / fn / member-pointer are errors; base layout must
    match; must be an lvalue (`is_lvalue_expr`); mutable ref cannot bind to a
    const-root (`const_ref_root`: local `const T&` or member/index chain from
    one); result is `(&expr)`.
  - layout compatibility ignores top-level const: mutable value -> `const T&`
    is allowed; mutable ref -> `const T&` param is allowed.
- `const T&` is read-only: assignment through it is an error (`const_ref_root`,
  5351). Passing a `const T&` to a mutable `T&` param fails `match_score`.
- `return` with a ref return type uses `expr_as(..., Ty::Ref)` ->
  `ref_bind_expr`, so `return p.x;` emits `return (&p->x);` and
  `return a;` (ref param) returns its pointer. Assignment to a call result
  works because the target is `Ty::Ref` and is lvalue (`(*call()) = v`).
- Escape checks: a local reference tracks where it came from
  (`Scope::ref_from`, `ref_origin_of`). Returning a reference to a local value
  is an error; returning a reference parameter or outer object is allowed.
  A struct/class value whose reference field was bound to a caller local is
  marked escaped (`ctor_binds_local`, 5606) and cannot be returned.
- Reference fields: allowed in classes/structs/enum-class variants, forbidden
  in enum struct. No default initializer; every constructor must list every
  reference field in `: field(expr)` (`validate_ref_field_ctors`, 2369). Such
  a type can only be built with a constructor (not `Type { ... }`).
## 5. anonymous types, `c8[]`, array literals
- Syntax: `{ T; U name; }`; unnamed fields are valid only in function return
  types (`require_named_anonymous_fields`, parser.rs:2116); other positions
  need names. `c8[]` parses to anonymous fields
  `data: c8** const*` (parser mods [Pointer, Const, Pointer]) and
  `length: const usize`.
- Structural identity ignores field names: C name is
  `__xpp_anon_<hex hash of the field type list>` (`anon_hash`, 877); fields are
  stored positionally `f0`, `f1`, ... (`emit_anon_ty`, 1409). A typedef is
  emitted once for every anonymous type seen in signatures, locals, fields,
  globals and expressions. Member access uses the declared name to find `.f<i>`
  (`Expr::Member`, 5454).
- Tuple init `{ a, b }`: `expr_as` converts against the expected anonymous type
  into `((__xpp_anon_X){ .f0 = a, .f1 = b })`; count and per-field types are
  checked. Arrays passed/assigned work by structural compatibility (same field
  layout ignoring labels, cost 1).
- Array literal `[a, b, ...]`: type from context or first element:
  anonymous `{ (element const)* data; const usize length; }`
  (`array_literal_type`, 3452). Lowering (`array_literal_expr_as`, 6094):
  `({ T __xpp_items[] = { ... }; T const* __xpp_copy =
  (T const*)malloc(sizeof(T)*n); memcpy(...); __xpp_copy; })` packed as
  `((anon){ .f0 = data, .f1 = n })`; empty literal is `{ NULL, 0 }`.
  `.data` is `T const*`, so storing it in `T*` needs a cast `(T*)`.
- Any local/global whose type matches pointer/count anonymous
  (`fields == [Ptr(_), usize]`) gets cleanup `__xpp_array_free_<hash>` calling
  `free((void*)value->f0)` pushed on the scope dtor list (`emit_anon_ty` 1421,
  `decl_lines` 4815). Returning that local variable removes the cleanup
  (transfer, `transfer_returned_array`, 4643). Global cleanup runs at exit.
## 6. member function pointers
- Types (`parse_type` "method" branch, parser.rs:2193; `ty_in`, cgen.rs:2775):
  - `method R(Args)` = bound pointer. `Ty::BoundMethod { ret, params }`. C:
    `typedef R (*__xpp_mfn_H)(void*, Args...);` and
    `typedef struct { __xpp_mfn_H fn; void* obj; } __xpp_bm_H;` where H hashes
    the signature (`make_bound_method_ty`, 2861). Target type is erased, so
    bound pointers with the same signature are interchangeable across targets.
  - `method Type::R(Args)` (also `Type<T>::R(Args)`) = unbound pointer
    `Ty::UnboundMethod { target, ret, params }`. C: ordinary function pointer
    `R (*)(Type*, Args...)` (`__xpp_fn_H`). Target must be a struct/class.
  - `*`/`&` modifiers on a member-pointer type are errors.
- Creating values:
  - `&obj.method` / `&ptr->method` -> `((bm){ .fn = ((mfn)(&Cmethod)),
    .obj = (void*)(&obj) })` (or `(void*)(ptr)` for `->`). Stores the receiver
    address, so later changes to the object are visible (`bound_method_ptr_expr`,
    5934). Works for extension methods too.
  - `&Type::method` -> `((unbound_ty)(&Cmethod))`
    (`unbound_method_ptr_expr`, 5961). Works for extension methods.
  - Overloads are resolved against the expected function/member-pointer type
    (`addr_of_overload_expected`, 5982); more than one match is ambiguous.
- Calls:
  - bound `f(args...)`: `({ bm c = f; if (c.fn == NULL || c.obj == NULL)
    __xpp_null_function_call(); c.fn(c.obj, args...); })` (`call`, 6271).
  - unbound `f->(recv, args...)`: `({ ty c = f; if (c == NULL)
    __xpp_null_function_call(); c(recv_ptr, args...); })` (`ArrowCall`, 5311).
    Receiver may be a value lvalue (`&recv`), a pointer, or a ref; its value or
    pointer must match the target layout. Unbound called without `->(...)` is
    an error.
- null / init / compare: `null` is `((bm){0})` for bound and `NULL` for unbound
  / function pointers (`expr_as`, 5872). Uninitialized locals are `{0}` /
  `NULL` (`decl_lines`, 4764). `==`/`!=` with null: bound compares `.fn ==
  NULL`; bound==bound compares both `.fn` and `.obj` (`bound_eq_cond`, 6172);
  unbound compares C pointers. Ordered comparisons are errors.
## 7. casts, literal fitting, overload resolution, variadic
- C-style cast `(Type)expr`: parsed when `(` is followed by `const` or a known
  type name and `parse_type` + `)` succeeds (`parse_primary`, parser.rs:2950).
  Emitted `((CType)(expr))`. `cast_check` (3143) allows: pointer target from a
  pointer or `null`; `void` target from scalar/pointer/fn/ptr-method (as `void`
  no value); scalar/enum target from scalar/int literal/enum; plain enum target
  from scalar; fn/bound/unbound target from same-layout function type. Struct/
  class targets, pointer<->integer conversions are errors. Casts ignore const
  (`(u32*)(&c)` where `&c` is `const u32*` is allowed).
- Builtin conversions `u32(x)` (`call`, 6271): one scalar/enum/int-literal arg;
  emitted `((uint32_t)(x))`; wrap-around is C cast behavior.
- Literal typing: integer literals are `Ty::IntLit(v)` (uses `ULL` suffix when
  value > i32::MAX); negative literal is `Unary Neg` of IntLit and
  `int_literal_value` returns `-v` for bounds checks. `let x = 300` infers
  `u16`: `smallest_unsigned` (742) picks the smallest unsigned that fits.
- `match_score` (5712) conversion costs: exact = 0; integer literal fitting
  target bounds = 1 (width = target bits); float literal to f32 = 1, f64 = 0;
  char c8 = 0, c32 = widen(32); integer widening same signedness = 2; float
  widening = 2; null -> pointer/fn/member-pointer = 1; same-layout pointer =
  cost 1; pointer<->void* = 3; anon structural same layout ignoring names = 1;
  reference binding = 0. Signed<->unsigned implicit conversion is an error.
  Dropping const from a pointer is an error.
- Overload selection (`resolve_function_list` 3526, `resolve_method` 3624,
  `resolve_ctor` 3686): candidates with the same parameter type list for the
  same name are a compile error. Candidates must match arg count; each must
  pass `score_args` (sum of per-arg costs). Lowest total cost wins; equal cost
  is "ambiguous call" (code compares `cost` only; `width` is not used in the
  comparison at this HEAD). Non-generic vs generic and comptime-kind overloads
  are chosen earlier in mono.rs. C names for multiple overloads get `__ovN` in
  source order; a single overload keeps the plain name.
- Variadic extern `...`: only `extern("C")` declarations (`parse_extern_params`,
  parser.rs:659; lexed as `..` then `.`). Call requires at least the fixed
  params; fixed params are converted with `args_for`, extra args are emitted as
  plain expressions with no type check. Taking the address of a variadic extern
  is an error (`function_ty`, 2888).
## 8. function signature aliases
- Syntax: `Type name(params) { body } alias1, alias2, ... ;` (`parse_function_at`,
  parser.rs:1688; `parse_class_member` for methods is the same rest parser).
  Aliases may follow only a function body; comma-separated; all end with one
  `;`. Prescan recognizes them and adds a `TypeAlias` symbol in the same
  scope with `refs = [function name]`, inheriting the function's visibility
  (`function_aliases`, parser.rs:934).
- Meaning: the alias names the function's function-pointer type `Ret(Params)`
  (`alias_ty`, cgen.rs:2924), so it can be used as a local/param/field/return
  type and as an expected type for `&overload`. It resolves the function in the
  alias's parent scope and errors if that name is not a function; a
  self-reference depth guard reports `refers to itself`. A comptime function
  can have an alias; taking `&fn` through the alias makes the comptime fn emit
  as a runtime-callable C function when used from runtime code.
- Inline function-pointer type `Ret(P1, P2)` (no parameter names, spaces are
  allowed, e.g. `void( void*)`): parsed in `parse_type` after the base type
  when `(` follows (parser.rs:2372). It is the same `Ty::Fn` type as an alias.
  `*`/`&` directly on a function-pointer type is an error. `&name` of a
  non-overloaded function or extern function yields that pointer; `&overload`
  needs an expected function-pointer type.

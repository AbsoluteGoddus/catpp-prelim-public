# Operator overloading and literal suffix operators

Status: closed. This spec records the design choices and final status for
general operator overloading and literal suffix operators in Catpp v0. All
listed operators work in AetherC and the interpreter.

## Operator set

All operators that X++ has (plus the new compound assignments and `=>`) can
be overloaded. The operator spelling is written directly after the word
`operator`, as the existing `operator.` and `operator->` already do.

| Spelling | Kind | Form | Builtin behavior |
|---|---|---|---|
| `operator.` | member access fallback | member, 1 param (`c8*`), returns `T&` | existing rules, unchanged |
| `operator->` | arrow | member, 0 params | existing rules, unchanged |
| `operator=` | assignment | member 1 param or free 2 | builtin copy for structs without it |
| `operator+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` | compound assignment | member 1 param or free 2 | builtin for primitives |
| `operator+` `-` `*` `/` `%` | arithmetic | member 1 param or free 2 params | builtin for primitives |
| `operator==` `!=` | equality | member 1 or free 2 | builtin for primitives |
| `operator<` `<=` `>` `>=` | ordering | member 1 or free 2 | builtin for primitives |
| `operator&&` `\|\|` | logical | member 1 or free 2 | builtin for primitives; overloaded form evaluates both operands |
| `operator&` `\|` `^` | bitwise | member 1 or free 2 | builtin for primitives |
| `operator<<` `>>` | shifts | not added | out of scope (X++ has no shift operators) |
| `operator!` `~` `+` `-` `&` `*` | unary | member 0 params or free 1 | builtin for primitives (`&x` stays address-of) |
| `operator++` `--` | prefix increment/decrement | member 0 or free 1 | builtin `++x` is `x += 1`, `--x` is `x -= 1` |
| `operator[]` | subscript | member 1 param or free 2 | builtin for pointers/arrays/strings |
| `operator()` | call | member any params or free (receiver + params) | call of function pointers, lambdas, constructors, conversions unchanged |
| `operator=>` | arrow-map binary operator | member 1 or free 2 | none for primitives: user types only |
| `operator"ms"` | literal suffix | free function, 1 param | builtin type suffixes, see below |

New lexical tokens: `%=`, `&=`, `|=`, `^=`, `++`, `--`. `<<` and `>>` are not
added as tokens (see out of scope).

## Declaration syntax

```xpp
struct Vec {
    i32 x;
    Vec operator+(const Vec& o) { return Vec { .x = this->x + o.x }; };
    Vec& operator+=(i32 d) { this->x = this->x + d; return *this; };
    i32& operator[](u32 i) { return this->x; };
    i32 operator()(i32 a) { return this->x + a; };
    bool operator==(const Vec& o) { return this->x == o.x; };
};
Vec operator*(const Vec& a, i32 k) { return Vec { .x = a.x * k }; };
Vec operator-(const Vec& v) { return Vec { .x = 0 - v.x }; };
Vec operator=> (i32 k) { return Vec { .x = this->x * k }; };   // member form
// literal suffix operators take a string after operator, not an identifier:
//   operator "ms"<T: type>(T num)
```

Positional struct initializers are also supported: `Vec { a, b }` fills the
struct fields in declaration order. The type name starts with an uppercase
letter. The named form `Vec { .x = a, .y = b }` is unchanged, and both forms
work in AetherC and the interpreter.

A literal suffix operator is written with a string after `operator`:

```xpp
Ms operator "ms"<T: type>(T num) { return Ms { .n = u64(num) }; };
u64 operator "double"(u64 n) { return n * 2u64; };
```

The name stored in the AST and symbol table is `operator` plus the spelling
(`operator+`, `operator[]`, `operator()`, `operator=>`, `operator++`) or
`operator` plus the string literal text (`operator"ms"`). This keeps the
existing method-name model: no new keyword and no new AST node kind.

## Lookup and overload resolution

Operators are resolved by the processing pass after name checking, using the
inferred static type of each operand. A resolved operator expression is
lowered to an ordinary call in the AST: member form `a.operator+(b)`, free
form `operator+(a, b)`. AetherC and the interpreter then see normal method
and function calls, so they use their existing call, overload, reference
return and generic instantiation paths.

Rules:

1. **Builtin types first.** If no operand has a user-defined struct or enum
   struct type, the expression keeps its builtin meaning exactly as today.
   A free `operator+(i32, i32)` is never selected for `1 + 2`. This keeps
   all primitive arithmetic byte-for-byte unchanged.
2. **User types.** If any operand has a struct or enum struct type, the
   operator must be declared. Member candidates (methods of the left
   operand's type, including methods injected by a bound extension) and free
   candidates (functions named `operator<op>` at module/namespace scope) are
   collected.
3. **Overload resolution.** Every candidate is scored by converting each
   operand to the matching parameter type:
   - exact type: cost 0; `const T&`/`T&` parameter with the same base type: 0;
   - an integer literal that fits the target integer type: cost 1;
   - same-signedness integer widening: cost 2; `f32` to `f64`: cost 2;
   - `f64` float literal: cost 0, `f32` float literal: cost 1;
   - anything else does not match.
   The lowest total cost wins. On a tie, a member candidate beats a free
   candidate; a tie inside the same group is a compile error (E4014).
4. **Templates.** Generic operators are instantiated like other generics.
   Methods of a generic struct substitute the receiver's type arguments for
   the struct type parameters. A generic free operator gets its type
   arguments from the call site (for suffix operators, from the literal
   type). Overloads with a generic and a non-generic candidate are scored
   like other overloads.
5. **Missing operator.** If operands need an operator and no candidate
   matches, the compiler reports E4014 with the operand types in the message
   and a hint. If a declaration has a wrong arity or form, the compiler
   reports E4016 at the declaration.
6. **Assignment.** `a = b` on a struct with `operator=` lowers to a member
   call. Without `operator=` it stays the builtin copy assignment. `+=` and
   the other compound assignments need their own operator; they do not fall
   back to `+` and `=`. A missing compound operator on a struct is E4014.
7. **Member form** is required for `operator.` and `operator->`, and is the
   only form for suffix operators. Other operators accept both forms. A free
   operator function must not be declared inside a struct or extension;
   validation reports E4016.
8. Only user-defined struct and enum struct types dispatch to overloads;
   pointers, arrays, strings, numbers and booleans always use builtin
   behavior. (Operators on enum structs also work through the same lookup.)

### `==`/`!=` and `< <= > >=` when only one is defined

If the exact operator is declared, it is used. If it is not declared and the
operands are user types, these operators are synthesized from the base
operator like C++20 rewrites:

| Written | Needs | Lowered to |
|---|---|---|
| `a != b` | `==` | `!(a == b)` |
| `a > b` | `<` | `b < a` |
| `a <= b` | `<` | `!(b < a)` |
| `a >= b` | `<` | `!(a < b)` |

The synthesized call is a normal operator call, so lookup and resolution
rules above apply. If the base operator is also missing, the error names the
written operator and the base operator it needs. Comparisons return `bool`
in the builtin case; an overloaded comparison returns its declared type.

## `=>` as an overloadable operator

`=>` in X++ today introduces a lambda body (`(params) => { ... }`) and APEX
match paths (`{id => expr;}` inside APEX text). Neither form changes.

As an expression operator, `=>` is a binary, right-associative operator with
the lowest precedence above assignment: `a = b => c` groups as
`a = (b => c)`, and `a + b => c` groups as `(a + b) => c`.

Meaning chosen: `lhs => rhs` is a user-definable "map/convert" operator.
X++ has no builtin value operation for it; using `=>` on primitives without
a declared operator is E4014. A declaration is `T operator=>(U rhs)` (member)
or `T operator=>(L lhs, U rhs)` (free). Examples in tests: scale a vector by
a right-hand factor, or convert a tagged value to a number.

A parenthesized left side directly before `=>` (`(x) => y`) is lambda syntax
and is not an operator expression.

## Prefix `++` and `--`

Only the prefix forms are added (`++x`, `--x`). They are unary operators.
For user types they call `operator++`/`operator--` (member with no
parameters or free with one). For builtin operands the lowering is
`x += 1` / `x -= 1`, which keeps the new value. Postfix `x++`/`x--` is out of
scope. The lexer now produces one token for adjacent `++` or `--`.

## Literal suffix operators

### Lexing

A number (integer or float) followed directly by identifier characters is one
token. The run of letters, digits and underscores after the number is the
suffix text. Example: `10ms` is the number `10` with suffix `ms`; `1.5f32` is
the float `1.5` with suffix `f32`. Whitespace ends the number, so `10 ms` is
still two tokens.

Suffix text is case sensitive: `10MS` is suffix `MS`, not `ms`. Matching is
by the whole suffix run (longest match wins: `10msx` is suffix `msx` and does
not fall back to `ms`; if both `m` and `ms` exist, `10ms` picks `ms`).
The number part keeps its value. The suffix never changes the value; it picks
the operator or the type.

An unknown suffix in expression position is a compile error E4015 (not a
parse of number plus identifier).

### Builtin suffix operators

The language defines suffix operators for the standard integer and float
types by default:

```xpp
u8 operator "u8"<T: type>(T n);   // built in, no declaration needed
u16 "u16", u32 "u32", u64 "u64", usize "usize"
i8 "i8", i16 "i16", i32 "i32", i64 "i64", isize "isize"
f32 "f32", f64 "f64"
```

So `10u64` has type `u64`, `10i32` has type `i32`, `1.5f32` has type `f32`,
and `10usize` has type `usize`. In `safe`-style code the suffix is what pins
the type: `let x = 10u64;` has type `u64` without a declared type. A suffixed
literal bypasses the "smallest fitting number" rule for bare literals (a bare
non-negative integer literal is the smallest unsigned type that fits, else
signed; a bare float literal is `f64`).

Lowering: a builtin-suffixed literal becomes a cast node `(u64) 10`, which the
existing generators and the interpreter already handle. `10u64` keeps the
value 10 and gets type `u64`.

### User-defined suffix operators

A suffix operator is a free function (module or namespace scope) named
`operator"<suffix>"` with one parameter. It can be a template or a plain
function:

```xpp
struct Ms { u64 n; u64 v() { return this->n; } };
Ms operator "ms"<T: type>(T num) { return Ms { .n = u64(num) }; };
Ms operator "s"<T: type>(T num) { return Ms { .n = u64(num) * 1000u64 }; };
u64 operator "k"(u64 n) { return n * 1024u64; };
```

Resolution for a suffixed literal with suffix `s`:

1. If `s` is one of the builtin type suffixes above, it is the builtin
   operator (a builtin suffix wins over a user declaration with the same
   name).
2. Otherwise the compiler looks up free functions named `operator"s"` and
   scores the literal argument against their parameter types using the rules
   above. A literal with no suffix has the type that the smallest-fitting
   rule gives it (`u8` for `10`, `f64` for `1.5`).
3. If the chosen operator has type parameters, the compiler passes the
   literal type as the explicit type argument: `10ms` with
   `operator"ms"<T: type>(T num)` becomes `operator"ms"<u8>(10)`.
4. No candidate is E4015 with the suffix text and hint; an ambiguous tie is
E4015 too.

Suffix operators declared inside a struct or extension are rejected (E4016).
The string must contain only identifier characters (`[A-Za-z_][A-Za-z0-9_]*`).

## Error codes added

| Code | Meaning |
|---|---|
| `E4014` | No matching operator for the operand types (or ambiguous). |
| `E4015` | Unknown or ambiguous literal suffix, or invalid suffix text. |
| `E4016` | Invalid operator declaration (wrong parameter count, wrong form, or a suffix operator not at module scope). |

All three use the normal diagnostic pipeline, so human and agent views show
the same code, span, message and help. E4007 keeps its text for the existing
`operator.` and `operator->` rules.

## C++ operators not supported or not overloadable in X++

These C++ operators are not available in X++ or cannot be overloaded. None
are implemented in this task; the user decides which should be added.

- `<=>` three-way comparison: no X++ token; `==` and `<` drive derived
  comparisons instead.
- `.*` and `->*` pointer-to-member operators: no member-pointer type or
  syntax; `.*` is not overloadable in C++ either.
- `,` comma operator: no overloadable comma expression.
- `new`, `new[]`, `delete`, `delete[]`: X++ has no allocation operators.
- `?:` ternary conditional: not an overloadable operator.
- Postfix `++` and `--`: X++ has only prefix forms.
- `<<`, `>>`, `<<=`, `>>=`: no shift or stream operators in X++.
- `::` scope resolution: X++ uses module and type paths; it is not an
  overloadable operator.
- `sizeof`, `alignof`, `typeid`: builtin or unavailable query forms, not
  overloadable operators.
- `static_cast`, `dynamic_cast`, `const_cast`, `reinterpret_cast`: X++ uses
  `T(x)` conversions and declared conversion operators instead.

## Wave 12 spec sweep (closing the operator list)

Checked against this spec; no new operator semantics were invented:

| Item | Status | Why |
|---|---|---|
| `operator=>` | in, implemented | Binary right-associative operator above assignment; member or free. Works in generic/template bodies at instantiation and in `safe` blocks in both backends. |
| User literal suffixes (`operator "ms"`) | in, implemented | Free suffix operator with one parameter; quoted text is the suffix; template suffix gets literal type as explicit type argument. Works inside templates. |
| Builtin literal suffixes (`u64 operator "u64"`) | in by default, implemented | Builtin type suffix wins over any user declaration with the same text; `10u64` keeps value 10 and has type `u64`, bypassing smallest-fitting. Works inside templates and with `Var`. |
| `<<`, `>>`, `<<=`, `>>=` | out | X++ has no shift or stream operators and adding tokens would conflict with nested generic `>>` parsing. |
| `::` | out | Scope resolution is module/type syntax, not an overloadable operator. |
| `,` comma | out | X++ has no overloadable comma expression. |
| Four casts (`static_cast`, `dynamic_cast`, `const_cast`, `reinterpret_cast`) | out | X++ uses `T(x)` conversions and declared conversion operators instead. |
| `?:` | out | Ternary conditional is not an overloadable operator in this language. |

## Out of scope

- `<<` and `>>` shift operators (they are not in X++ today; adding tokens for
  them would conflict with nested generic `>>` parsing).
- Postfix `++`/`--`, ternary `?:`, comma operator, `new`/`delete`, member
  pointers (`->*`, `.*`) and pointer-to-member operators.
- Overloading operators for primitive-only parameter lists. Builtin types
  never dispatch to user operators.
- User declarations replacing builtin type suffixes (`operator "u64"`).
- Suffixed literals in switch case labels and other places that store labels
  as raw text.
- Conversions (`operator T()`) and user-defined literal prefixes.
- Suffix operators with parameters other than the literal value.

## Implementation order (commits)

1. This plan note.
2. General operator overloading: new tokens, operator names in the parser,
   declaration validation, lookup/scoring, lowering to calls, diagnostics,
   interpreter support for reference-returning `operator[]` lvalues, tests.
3. Literal suffix operators: lexer suffix run, builtin suffixes, user
   suffix lookup and template type argument, diagnostics, tests.
4. Full tests for every operator (member and free), primitive behavior,
   suffix resolution, unknown suffix error, resolution with conversions,
   nested/chained use, plus the existing `operator.`/`operator->` tests.

## Implementation notes

- Batches 1-4 are implemented in `code/v0/shared/lexer.xpp`,
  `shared/parser/items.xpp`, `compiler/process/operators.xpp`, `aetherc` and
  `interpreter`. Tests: `run_operator_ops`, `run_operator_overload`,
  `run_operator_chain`, `run_operator_ext`, `run_operator_suffix` and the
  matching `interp_operator_*` and `proc_operator_*` tests.
- `operator.` and `operator->` keep their existing rules. `Var` tables use
  `operator.` for keys and `[]` for a hidden key. `operator=>` is a binary
  right-associative method or free operator above assignment; `(x) => y` stays
  a lambda.
- Batch 5: the built-in suffixes `u8`..`u64`, `usize`, `i8`..`i64`, `isize`,
  `f32`, `f64` are built-in suffix operators defined by default. They resolve
  as the built-in operator `operator "u64"<T: type>(T num)` (and the other
  type names) before any user suffix operator. `10u64` and `1.5f32` therefore
  keep the literal value and get the named type. Lexer suffix text is stored in
  the number token and passed to parser `IntLit`/`FloatLit` `text2`.
- Final status: all operators in the table above work in both AetherC and the
  interpreter, including member and free forms, unary and compound forms,
  reference-returning `operator[]`, `operator.` on `Var` tables with hidden
  keys, `operator=>` and literal suffix operators. `!=` is derived from `==`;
  `>`, `<=` and `>=` are derived from `<`. `<=>` is not an X++ operator.
- Positional struct initializers (`Vec { a, b }`) are parsed and mapped to
  fields in declaration order by `fix_positional_init` in
  `compiler/process/operators.xpp`; the parser accepts them in
  `shared/parser/exprs.xpp` (commit `37db33a`).
- The interpreter binds a local reference variable `T& q = expr` to the
  lvalue cell of `expr`, so writes through `q` update the referenced field,
  including a reference returned by `operator[]` (commit `790bff9`).
- Batch 6: full suite 612/612, selfhost stage 2 and stage 3 C identical, LSP
  build and tests, demos 20/20, stress 208/208, `api_selftest.sh` and
  `cache_ext_include.sh` pass. Cold build 6.165 s wall (5.985 s catpp timing)
  and warm no-op 0.929 s wall (0.781 s catpp timing), 63 split modules.

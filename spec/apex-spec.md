# APEX — Aether Parsing Expression

## [A]ether [P]arsing [Ex]pression

**Last updated: 2026-09-05**
**Revision: 2**

---

## 1. What it is

APEX is a custom pattern and grammar notation designed to replace regular expressions in situations where typed, readable, and expressive pattern matching is useful.

APEX is technically a context-sensitive, PEG-like pattern system with:

* typed pattern matching;
* implicit save slots;
* back-references;
* predicate wildcards;
* lazy repetition;
* arbitrary "until" matching;
* conjunctive constraints;
* forward references;
* recursive grammar support.

APEX is more expressive than classical regular expressions and is intended to be useful for structured text, programming-language syntax, file formats, and other parsing tasks.

APEX does not attempt to replace ordinary code. If a constraint becomes more naturally expressed as procedural logic than as a pattern, it should be implemented as code instead.

---

# 2. Execution Model

APEX matching follows this conceptual pipeline:

```text
APEX source
    ↓
Parse
    ↓
SAST construction
    ↓
SAST finalization
    ↓
Reference resolution
    ↓
match(input)
    ↓
result + finished flag
```

### 2.1 SAST

`SAST` means **Static Abstract Syntax Tree**.

"Static" means that the compiled pattern is constructed once and reused across calls to `match()`. It does not mean that the C++ object itself is `static`.

A finalized SAST may contain cyclic references. Therefore, although the original APEX source is parsed into a finite structure, the resulting SAST is conceptually a **graph rather than necessarily a tree**.

For example:

```text
<$class>: {... | <?class>};
```

does not recursively expand `class` while constructing the SAST.

Instead, `<?class>` initially creates an unresolved reference:

```text
class → unresolved("class")
```

After SAST construction, the reference is resolved:

```text
class ───────┐
 ↑           │
 └───────────┘
```

The reference points to the already-created definition rather than creating another copy of it.

This allows recursive grammars without infinitely expanding the SAST.

### 2.2 Matching

A matcher has a context attached to it before use.

Conceptually:

```cpp
APEX my_matcher;
my_matcher.add_context(APEX::Context::default());

String result = my_matcher.match(
    String apex_string,
    String input,
    &bool finished
);
```

A pre-compiled SAST may also be matched directly:

```cpp
String result = my_matcher.match(
    APEX::StaticAbstractSyntaxTree sast,
    String input,
    &bool finished
);
```

### 2.3 `finished`

`finished` is a boolean indicating whether the complete match path was satisfied.

* `true` — the entire SAST was successfully satisfied.
* `false` — matching stopped before the complete SAST was satisfied.

APEX matches as far as the pattern permits. If matching cannot continue, the implementation returns the portion matched so far and sets `finished` to `false`.

---

# 3. Context

A context is attached to a matcher before matching.

The context has two conceptual parts.

## 3.1 Pre-construction definitions

Pre-construction definitions exist before any APEX source is compiled.

These include:

* axioms;
* predicate/function bindings;
* other implementation-defined primitives.

### Axioms

Axioms are reserved primitive types such as:

```text
char
bool
u8
u16
u32
u64
umax
i8
i16
i32
i64
imax
float
string
```

Axioms cannot be overwritten.

Attempting to define an existing axiom is an error.

### Function bindings

Predicate functions such as:

```text
<&is_alpha(...)>
<&is_alnum(...)>
```

are also supplied by the context.

---

## 3.2 Context Header

The context header is prepended conceptually to every APEX source before SAST construction.

It may contain reusable standard definitions.

For example:

```text
<$string>: <$char>+;
```

The context header can therefore define commonly useful APEX types without making them primitive language features.

The first use of a type name is determined by its first appearance in the complete compiled SAST, with the context header considered before the pattern itself.

---

# 4. Statements and Separators

Every APEX statement ends with `;`.

This includes:

* type definitions;
* match-path declarations;
* other top-level definitions.

Semicolons may appear inside identifiers or literals where syntactically valid, for example:

```text
<!;abc>
```

although doing so is strongly discouraged for readability.

---

## 4.1 Match-Path Declarations

An APEX source may contain **one or more explicitly declared match-paths**.

Each match-path is declared with the following syntax:

```text
{<!num:u64> => <!expr:apex>;}
```

Where:

* `<!num:u64>` is a unique unsigned 64-bit integer identifier for this match-path;
* `<!expr:apex>` is the APEX pattern expression this path matches.

For example:

```text
<$ws>:   (' ' | '\t' | '\n')+;
<$ident>: <&is_identifier()>;

{0 => <$ws>;}
{1 => <$ident>;}
{2 => <$ws> <$ident>;}
```

All match-paths share the same type and definition namespace. A type defined once is visible to all match-paths in the same APEX source.

This allows a single APEX source — or file — to describe an entire grammar, with all sub-patterns compiled together into one SAST.

### Path identifiers

Path identifiers must be unique within an APEX source. Duplicate identifiers are an error.

Path identifiers do not need to be contiguous or ordered. The following is valid:

```text
{0 => 'a';}
{5 => 'b';}
{99 => 'c';}
```

### Selecting a match-path

When matching, the caller specifies which path to evaluate by its identifier:

```cpp
String result = my_matcher.match(
    APEX::StaticAbstractSyntaxTree sast,
    u32 path_id,
    String input,
    &bool finished
);
```

If no `path_id` is provided, behavior is implementation-defined. Implementations may default to path `0`, require explicit selection, or error.

### Legacy single match-path

An APEX source with no explicit match-path declarations and exactly one bare non-definition statement retains the original behavior for compatibility:

```text
<$fart>: 'fart';
<$fart>;
```

This is equivalent to:

```text
<$fart>: 'fart';
{0 => <$fart>;}
```

A bare non-definition statement mixed with explicit match-path declarations is an error.

---

# 5. Core Sigil Rules

APEX sigil expressions are enclosed in `<...>`.

The character immediately following `<` determines the sigil kind:

```text
!   named slot
$   type
&   predicate
?   forward reference
```

For example:

```text
<!name>
<$string>
<&is_alpha()>
<?expression>
```

Nesting `<>` inside another `<>` is forbidden.

Use parentheses for grouping inside a sigil where applicable.

Simple identifiers inside a sigil do not require additional parentheses.

---

# 6. Named Slots — `<!name>`

Named slots provide implicit save slots and back-references.

```text
<!name>
<!name:type>
```

### `<!name>`

A name without a type is a back-reference.

It matches exactly what the named slot currently contains.

### `<!name:type>`

A typed named slot matches a value of the specified type and saves the result under `name`.

The first occurrence performs the initial match-and-save.

Subsequent untyped occurrences refer to the currently saved value.

Subsequent typed occurrences match a new value and overwrite the existing value.

Example:

```text
<!quote:char>...<!quote>
```

This means:

1. match a character;
2. save it as `quote`;
3. match anything lazily until the next `quote`;
4. match the saved character.

Thus:

```text
"hello"
```

can match, while:

```text
"hello'
```

cannot.

By contrast:

```text
<!quote:char>...<!quote:char>
```

matches a new character at the end and overwrites `quote`.

---

## 6.1 Named-slot type definitions

Named slots may also be assigned a pattern:

```text
<!isAlpha>: (<$string> where <&is_alpha(x)>);
```

This defines the slot's associated pattern in the same general manner as other APEX definitions.

---

# 7. Type Slots — `<$type>`

Type slots represent typed pattern definitions.

```text
<$type>
<$type>: expr;
```

### `<$type>`

A type reference matches a value of the specified type.

### `<$type>: expr;`

Defines a new type named `type` using `expr`.

The first definition establishes the type.

Subsequent uses of `<$type>` are references to that type.

Example:

```text
<$digit>: '0' | '1' | '2' | '3' | '4' | '5' | '6' | '7' | '8' | '9';
<$digit>;
```

---

## 7.1 Axioms

The following primitive types are supplied by the context:

```text
char
bool

u8
u16
u32
u64
umax

i8
i16
i32
i64
imax

float
string
```

These cannot be overwritten.

---

## 7.2 Type shorthands

`int` is shorthand for the appropriate integer type:

* non-negative values use `umax`;
* negative values use `imax`.

`float` represents the widest matching floating-point type supported by the implementation.

---

## 7.3 Typed matching

Typed slots are greedy token matchers.

They consume the complete valid token represented by the type in one operation.

For example:

```text
<$u32>
```

on:

```text
1234abc
```

consumes:

```text
1234
```

as a single typed match.

---

# 8. `where` Clauses

Boolean predicates may be appended to a type definition using `where`.

`where` must appear at the end of the type definition.

Inside a `where` clause, `x` refers to the entire value matched by the left-hand side.

Example:

```text
<$alpha>: <$string> where <&is_alpha(x)>;
```

Multiple predicates can be combined using:

```text
&
|
```

Within a `where` clause, these operators are always Boolean operators.

Example:

```text
<$safe_alpha>:
    <$string>
    where <&is_alpha(x)> & <&is_safe(x)>;
```

---

# 9. Predicate Wildcards — `<&fn(...)>`

Predicate wildcards match values according to a context-provided predicate.

```text
<&fn()>
```

matches a value satisfying `fn`.

Examples:

```text
<&is_alpha()>
<&is_alnum()>
```

All predicate functions are implementation-defined and supplied by the context during pre-construction. APEX does not specify any particular set of predicate functions — the available predicates depend entirely on the context provided by the implementation.

Inside `<...>`, `&` denotes a predicate.

Outside `<...>`, `&` is not a standalone operator.

---

# 10. Forward References — `<?name>`

`<?name>` creates a **forward reference**.

It means:

> The referenced definition does not need to exist yet, but is expected to exist by the time the SAST is finalized.

Unlike a normal reference, a forward reference does not require the referenced definition to have already been constructed.

Example:

```text
<$foo>: <?bar>;
<$bar>: 'bar';
```

During initial SAST construction:

```text
foo → unresolved reference to bar
```

After all definitions have been parsed:

```text
foo ──→ bar
```

The unresolved reference is then solidified into a direct SAST reference.

---

## 10.1 Recursive definitions

Forward references make recursive grammars possible.

For example:

```text
<$class>: {... | <?class>};
```

The `<?class>` occurrence does **not** recursively construct another `class` SAST.

Instead, it creates a link which is resolved after the complete set of definitions has been parsed.

Therefore:

```text
A → B → A
```

is represented as a finite cyclic graph rather than an infinitely expanding tree.

This also permits mutually recursive definitions:

```text
<$A>: 'a' <?B>;
<$B>: 'b' <?A>;
```

The definitions are first constructed independently and their unresolved references are subsequently linked.

---

## 10.2 Unresolved references

Every forward reference must resolve during SAST finalization.

For example:

```text
<$foo>: <?does_not_exist>;
```

is invalid if no corresponding definition exists.

An unresolved forward reference after finalization is a compilation error.

A forward reference does not cause a new definition to be implicitly created.

---

# 11. Wildcards

APEX provides lazy wildcard operations.

## `*`

```text
expr*
```

Matches zero or more occurrences of `expr`.

It is postfix and binds tightly to the immediately preceding expression.

The repetition is lazy: it consumes only as much as necessary for the remainder of the pattern to match.

---

## `+`

```text
expr+
```

Matches one or more occurrences of `expr`.

It is also postfix, tightly binding, and lazy.

---

## `...`

```text
A...B
```

means:

1. match `A`;
2. lazily consume anything;
3. stop when `B` can match;
4. consume `B` as part of the match.

Conceptually:

```text
A...B
```

is equivalent to:

```text
A(...B)
```

where the wildcard searches lazily for `B`.

Examples:

```text
'a'...'b'
```

matches:

```text
ab
aXYZb
```

and:

```text
<$char>+...')'
```

matches characters until and including the next `)`.

If the terminator never matches, matching stops with `finished = false`.

If `...` appears without an explicit terminator at the end of a pattern, it consumes input until exhaustion.

---

# 12. Degenerate Wildcard Cases

`*` and `+` applied to a zero-width or empty match are legal.

Such constructs may be vacuous or ambiguous and implementations may issue warnings.

For example:

```text
~('a'*)
```

can degenerate into a lazy wildcard if the operand can match the empty string.

Degenerate constructs are not necessarily syntax errors.

---

# 13. Negation — `~`

```text
~expr
```

matches what the immediately following expression would not match.

`~` is a loose prefix operator.

For example:

```text
~'a'*
```

is interpreted as:

```text
~('a'*)
```

The operand still determines the consumed span. Negation changes the accepted set rather than independently determining a new span.

Example:

```text
~<$u8>
```

represents a value which does not satisfy `<$u8>`.

If the operand itself matches nothing or is otherwise zero-width, negation can result in degenerate behavior. Such constructs are legal but may produce implementation warnings.

---

# 14. Repetition Quantifier — `#a..b`

```text
expr#a..b
```

matches `expr` between `a` and `b` times, inclusive.

```text
expr#a..*
```

matches `expr` at least `a` times, with no upper bound.

The bounds are unsigned 64-bit integer literals.

`#` is only a repetition operator outside `<...>`.

Examples:

```text
<$u8>#2..5
```

matches between two and five `u8` values.

```text
('a' | 'b')#3..*
```

matches three or more repetitions of either `a` or `b`.

To repeat a sequence, group it:

```text
('Hello' ', ')#3..3
```

matches:

```text
Hello, Hello, Hello,
```

---

# 15. Raw Blocks — `{...}`

Raw blocks invert the normal quoting convention.

Inside `{...}`:

* bare text is treated as literal text;
* `<!...>` remains an evaluated APEX expression;
* `(...)` remains an evaluated APEX group;
* `[...]` remains an evaluated APEX optional expression;
* `<<...>>` represents a literal `<>`;
* `((...))` represents literal parentheses;
* `[[...]]` represents literal square brackets.

Example:

```text
{abc<!name:u8>abc}
```

matches:

```text
abc
```

then a `u8`, then:

```text
abc
```

Another example:

```text
{hello (world|earth)}
```

matches literal:

```text
hello 
```

followed by the APEX group:

```text
(world|earth)
```

Thus either `world` or `earth` is accepted.

A literal sigil can be escaped:

```text
{<<tag>>}
```

matches:

```text
<tag>
```

A literal pair of parentheses can be escaped:

```text
{((parens))}
```

matches:

```text
(parens)
```

Optional expressions remain active inside raw blocks:

```text
{class[<!name:string>]}
```

therefore contains literal `class` followed by an evaluated optional expression.

The verbose equivalent of:

```text
{abc<!name:u8>abc}
```

is:

```text
'abc'<!name:u8>'abc'
```

---

# 16. Structural Syntax

APEX provides the following structural operators.

```text
[expr]
```

Optional expression. Matches zero or one occurrence.

```text
(expr)
```

Grouping and implicit sequencing.

```text
'abc'
```

Literal string. The contents must appear verbatim in the input.

```text
A | B
```

Alternation. Either `A` or `B` may match.

```text
A && B
```

Conjunctive constraint.

Both expressions are evaluated against the same input context. Both must succeed.

The match advances over the **combined span** — the region of input jointly consumed by both operands. Matching continues as long as both expressions can simultaneously satisfy the input. The moment either operand cannot match the current input, the compound stops.

For example:

```text
<$digit> && <$alnum>
```

matches input that is simultaneously a digit and an alphanumeric character. The compound advances character by character as long as both conditions hold.

If the two operands consume spans of incompatible lengths, the conjunctive match fails.

Sequencing is expressed through juxtaposition:

```text
A B C
```

means:

```text
A
then B
then C
```

There is no explicit sequencing operator.

---

# 17. User-Defined Tokens

APEX does not require a built-in lexical or token layer.

A "token" is simply a type defined by the user.

For example, whitespace can be defined:

```text
<$ws>: ' ' | '\t' | '\n';
```

A token can then be defined in terms of it:

```text
<$token>: <$ws> ...;
```

The exact definition of a token is entirely application-specific.

This allows APEX to be used at different abstraction levels.

For example, a grammar may explicitly distinguish:

```text
<$identifier>
<$number>
<$string_literal>
<$whitespace>
<$comment>
```

or it may define larger constructs directly.

APEX does not implicitly skip whitespace unless the user defines a pattern which does so.

---

# 18. Operator Precedence

From loosest to tightest:

```text
|                    alternation
&&                   conjunctive constraint
juxtaposition        sequencing
~                    negation
...                  until
*                    lazy repetition
# a..b               bounded repetition
```

Examples:

```text
'a' | 'b' && ~'x' 'c'
```

is interpreted as:

```text
'a' | ('b' && (~'x') 'c')
```

And:

```text
'a'*...'b'
```

is interpreted as:

```text
('a'*)...'b'
```

---

# 19. Example — C++ Class Definition

APEX can describe structured programming-language syntax.

For example, a simplified C++ class definition can be expressed conceptually as:

```text
<$ws>: (' ' | '\t' | '\n')+;
<$identifier>: <&is_identifier()>;
<$class_keyword>: 'class' <$ws>;
<$class_body>: '{' ... '}';
<$class>:
    <$class_keyword>
    <!name:identifier>
    <$ws>
    <$class_body>;
<$class>;
```

A more elaborate grammar can define members, access specifiers, inheritance, constructors, and nested classes as separate types.

For example:

```text
<$access>:
    'public' <$ws> ':' |
    'private' <$ws> ':' |
    'protected' <$ws> ':';

<$member>:
    <$access> |
    ...;

<$class_body>:
    '{' (<$member>)* '}';
```

The exact grammar is application-defined; APEX provides the mechanisms for expressing it.

---

# 20. Example — Recursive Expression Grammar

Forward references allow recursive programming-language grammars.

A simplified expression grammar could conceptually be written as:

```text
<$expression>:
    <$number>
    | '(' <?expression> ')'
    | <?expression> '+' <?expression>;
```

The references do not expand recursively during SAST construction.

Instead, they become links to the already-defined `expression` SAST.

This permits recursive and mutually recursive grammar structures while keeping SAST construction finite.

---

# 21. What APEX Is Not

APEX is:

* not runtime-dynamic;
* not a classical NFA/DFA regex engine;
* not restricted to regular languages;
* not dependent on an implicit lexer;
* not limited to non-recursive grammars.

APEX does not attempt to encode every possible semantic rule.

Complex constraints that are more naturally expressed procedurally should be implemented as code.

APEX is intended to describe **what structure should be accepted**, while ordinary program logic can determine what that structure means.

---

# 22. Design Philosophy

APEX follows several general principles.

### Explicitness

APEX does not silently insert behavior which the grammar did not request.

For example, whitespace is not automatically skipped.

If whitespace belongs in a token, define it as part of the token.

### Reusability

Common syntax can be defined once:

```text
<$identifier>: ...;
<$number>: ...;
<$string>: ...;
```

and reused throughout a grammar.

### Typed matching

Values can be matched according to meaningful types rather than treating all input as untyped characters.

### References instead of expansion

Definitions are represented as reusable SAST structures.

Forward references create links rather than repeatedly expanding definitions.

This is particularly important for recursive grammars.

### Code when appropriate

APEX should not become a replacement for general-purpose programming.

If a constraint becomes excessively complicated as a pattern, writing the corresponding logic as code is preferable.

---

# 23. Intended Applications

APEX can be used for:

* programming-language grammars;
* configuration files;
* structured text formats;
* source-code parsing;
* command-line syntax;
* serialization formats;
* custom file formats;
* validation of structured strings;
* lightweight parser definitions;
* other pattern-matching tasks where regular expressions become insufficient.

It is particularly suited to languages and formats where the structure is more naturally described through named, reusable patterns.

---

# 24. Future Plans

Potential future development includes:

* a standalone Aether/APEX library;
* compile-time pattern compilation;
* packrat-style memoization where useful;
* `std::meta` integration for automatically generated result structures from named slots;
* improved parser diagnostics;
* source-span information associated with matches and named slots;
* additional tooling for visualizing and debugging SAST graphs.

APEX will likely be slower than highly optimized classical regex implementations for large, simple text streams.

The intended tradeoff is readability, structure, typing, and expressiveness over raw throughput.

---

# 25. Summary of Core Syntax

```text
<!name>             named-slot back-reference
<!name:type>        typed match-and-save

<$type>             type reference
<$type>: expr;      type definition

<&fn(...)>          predicate wildcard

<?name>             unresolved forward reference

[expr]              optional
(expr)              grouping / sequencing

A | B               alternation
A && B              conjunctive constraint
~expr               negation

expr*               zero or more, lazy
expr+               one or more, lazy
expr#a..b            bounded repetition
expr#a..*            unbounded repetition

A...B               lazy until B, inclusive

{...}               raw/literal block

'text'              literal text

;                   statement terminator

{n => expr;}        explicit match-path declaration (id n, pattern expr)
```

The central compilation model is therefore:

```text
APEX source
    ↓
parse definitions
    ↓
construct finite SAST
    ↓
resolve <?forward-references>
    ↓
finalized SAST graph
    ↓
match(input)
```

A recursive definition such as:

```text
<$class>: {... | <?class>};
```

therefore remains finite at compile time while permitting recursive traversal at match time.

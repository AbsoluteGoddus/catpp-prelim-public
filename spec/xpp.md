# The X++ Language Specification

This document specifies the X++ language, its safety model and its toolchain. It describes the design, not what any compiler currently implements.

## 0. Conventions

- **must** states a rule. A program that breaks it is rejected, or traps where the text says so.
- **(open)** marks an undecided point, **(planned)** an agreed feature without full detail, and **(speculative)** an idea that is not committed.
- Where this document disagrees with itself, chapter 20 (command line) takes precedence.

### Contents

1. Introduction
2. Lexical structure
3. Types
4. Declarations
5. Structured types
6. Extensions and generics
7. Functions and lambdas
8. Expressions and statements
9. Operators and literals
10. Error handling
11. Ownership and references
12. Safety
13. Contracts and proving
14. Concurrency
15. Comptime
16. Macros and APEX
17. Modules and projects
18. Compilation and execution
19. C interop, low-level features and libraries
20. Command line and tooling
21. Implementations

Appendix A: Style conventions. Appendix B: Open questions.

## 1. Introduction

X++ is a language between C++ and Rust: **C++ grammar with Rust-style features**, including tagged unions, opt-in safety and strong compile-time execution.

Its goals are to be easy for C++ programmers, to be safe like Rust without being as limiting, and to be the language its author writes a game in. C++ compatibility is not a goal. X++ follows its own rules.

## 2. Lexical structure

- Source files use the extension `.xpp`.
- `//` starts a line comment. Doc comments are described in Appendix A.
- Consecutive single-line string literals join into one multi-line literal.
- `..` is the range operator. Three dots lex as `..` followed by `.`; handling `...` is left to the parser.
- **Keywords are versioned per module.** A module's `@xpp_std` attribute decides which words are keywords in it. To an older module, a newer keyword is a plain identifier. A newer keyword takes effect outside its module only when something from that module is called. Code emitted by comptime is parsed under the version of the module where it lands. Nested modules inherit their parent's version unless they set their own.
- A valid file ends in `}` (namespace) or `;`.
- Every file produces an implicit file-module token, from which the parser decides whether the file is the module or contains a `@static_root` module.

## 3. Types

### 3.1 Primitive types

| Group | Types |
|---|---|
| Unsigned | `u8 u16 u32 u64 usize` |
| Signed | `i8 i16 i32 i64 isize` |
| Floating point | `f32 f64` |
| Characters | `c8` (UTF-8 unit), `c16` (UTF-16 unit), `c32` (code point) |
| Other | `bool`, `void` |

There is no `int`, `float`, `double` or `char`. Whether a full `c8` character may be compressed into up to 32 bits is **(open)**.

### 3.2 Inference

- `let` works like C++ `auto`. Other declarations are written `type name = value;`.
- Integer types are inferred from usage. If usage gives no width, the type is `i32`, or wider if the value needs it. Storage may be shrunk where the value's range is proven.
- A literal next to a typed operand takes that type: in `a + 2`, where `a` is `u32`, the `2` is `u32`.
- `null`, `true` and `false` are literals.
- In a return statement, `Value(x)` and `Error(e)` may be written for `Result<T, E>::Value(x)` and `Result<T, E>::Error(e)`.
- Type-inferred braced initialisation, `Foo foo = { .a = 1 };`, works for local and global declarations; `{}` is the empty form and the field names must belong to `Foo`.

### 3.3 Conversions

- Conversions are written `MyType(value)` or `(MyType) value`.
- Numeric casts are checked. A constant that does not fit is a compile error; a runtime value that does not fit traps. Truncating and `Result`-returning forms are provided.
- Integer to float is approximate. Float to integer rounds, and traps on NaN or out of range.
- Implicit conversions will be loosened to C rules outside `safe`, and stay strict inside it **(planned)**. Warnings for them are **(planned)**.

### 3.4 Values, pointers and references

- A **value** (`u32 a;`) is the only owning kind. Its destructor runs when it leaves scope.
- A **pointer** (`u32* p;`) is as in C++.
- A **reference** (`u32& r;`) refers to a value, as in C++, under the rules of chapter 11.
- `const` and `static` behave as in C++.

### 3.5 Aliases, distinct and constrained types

```xpp
using Byte = u8;          // alias
using PlayerID = u8 {};   // distinct type

using Month = u8 where(u8 val) {
    §1 inv "month is at least 1": { val >= 1 };
    §2 inv "month is at most 12": { val <= 12 };
};
```

A type with braces or `where` is distinct, even if another type has the same conditions. The `where` parameter has the underlying type.

### 3.6 Arrays and tuples

- `T[]` is a non-owning view: the struct `{ T*, usize }`.
- `T[N]` owns `N` elements.
- A struct type with unnamed fields, such as `{ T*, usize }`, is a tuple. Its fields are unnamed in the type and named on destructuring.

```xpp
{ T*, usize } parts<T: type>(T[] arr) {
    return arr;
};

u32[3] arr = [1, 2, 3];
{ u32* data, usize length } = parts(arr);
```

### 3.7 Function and lambda types

- `u32(u32)` is a **function pointer**.
- `u32{u32}` is a **lambda with captures**: a code pointer and a data pointer.
- There are no anonymous types. See section 7.2.

## 4. Declarations

- Declarations follow C++: `type name;`, `type name = value;`, `type name(args) {...};`. There is no `fn` keyword.
- **Every statement and declaration ends with `;`**, including types, functions, `if`, `for`, `while`, `switch`, constructors, destructors and block traits.
- The exceptions are `namespace { }`, brace groups after a section label, attribute-like forms that are custom comptime grammar, and an `extern("C") { }` block, where `;` is optional.
- Functions must have a body. There are no prototypes or forward declarations, and declaration order does not matter. After `)`, a `{` makes a function and a `;` a variable.
- Bodyless declarations exist only in extension `required` blocks and in `extern("C")` predeclarations.
- A trailing identifier after a function body names its function-pointer type: `u32 add(u32 a, u32 b) {...} add_sig;`
- `u32 x(42);` is invalid. Write `u32 x = u32(42);`.

## 5. Structured types

### 5.1 struct and class

They share one form and differ in default visibility: `struct` members are public, `class` members are private.

- Members are fields (with optional default initialisers), methods, constructors and destructors. A function defined inside a `struct` produces a warning.
- Methods are called with `.` on values and `->` on pointers.
- `this` is a reference to the object: write `this.x`; `&this` gives its address. `Counter& same = this;` aliases the object. Comparing `this` compares the value; compare addresses with `&this == &other`. `this` follows the reference rules, so it can be used in safe code.
- `using this;` as the first statement of a method makes bare names refer to members. Elsewhere it is an error.
- `public:` and `private:` labels last until the next label or the end of the body; `public: { ... }` is also valid. `pub` marks a single item and beats a block. There is no `priv`.

### 5.2 Construction, destruction, copy and move

- Construct with `Handle h = Handle(...);`.
- Direct initialisation, `Foo f = Foo { .a = 42 };`, is valid for structs and primitives, not classes.
- A braced constructor with self-initialisation, `u32 x = u32{ .a = 1; .b = 2 };`, is **(planned)**.
- `~Foo()` destroys. Destructors run at scope exit in reverse order of initialisation.
- `Foo(const Foo& other)` defines `copy(x)`. It never runs implicitly.
- `move(x)` is a bitwise move and cannot be overridden.
- A type with neither member and only plainly copyable fields copies freely.

### 5.3 Enums

| Kind | Meaning |
|---|---|
| `enum` | Plain numbered variants, like C++ `enum class` |
| `enum struct` | Tagged union whose variants hold data only |
| `enum class` | Tagged union whose variants are classes sharing an interface |

```xpp
enum Color { Red, Green = 4, Blue, };

enum struct Maybe<T> {
    Some { T value; };
    None { };
};
```

- Plain enum values count upwards. `E::A` is the integer value, so `E::A()` is invalid.
- Variants of tagged unions are types. `Error::Empty` is the variant's type or integer representation depending on context; `Error::Empty()` creates a value. A variant converts to an integer where context requires and can be compared directly.
- Construction: `R::B { .a = 1 }`, `R::A`, or `K::B(args)`.
- An `enum struct` may have methods and operators, shared by all variants. `this` is a reference to the tagged union value.
- The standard library provides `Result<T, E>` (`Value { T val; }` and `Error { E err; }`) and `Option<T>` (`Value { T val; }` and `Empty { }`) in `libAether::TL`, declared in `safe`. Both have `value()` and `Result` also has `error()`, returning references and trapping on the wrong variant. Both declare `implicit operator bool`, and an explicit `operator T&()` guarded with `where`.

### 5.4 Matching

```xpp
switch (maybe) {
    Some: { use((maybe as Maybe::Some).value); };
    None: { };
};
```

- Inside a case, the value is known to be that variant.
- After an `if` that always leaves (return, trap, break) when the value is a given variant, the value is known not to be that variant on the else path. With two variants it is known to be the other one.
- Where a value is known to be one variant, that variant's fields are accessed directly, without `as`. Reading a variant field without narrowing is an error.
- `value as Enum::Variant` gives the variant's interface, for `enum struct` essentially a tuple of its data.
- Comparing variants while ignoring payload uses the right-hand side of `==`.
- There is no payload binding. An optional `Some(v):` form is **(open)**.

### 5.5 Optional members and unions

- `type name?;` declares an optional member, replaced at comptime by `Option<type>` from `libAether::TL`, which the constructor sets to `Empty`.
- Discriminated unions selected by a member's value are wanted **(open)**.

## 6. Extensions and generics

### 6.1 Extensions

`extension Name { ... };` defines functions for, and checks on, an extended type. Extensions replace classic inheritance.

```xpp
pub extension Allocator {
    required {
        comptime type PtrT();
        Result<PtrT(), AllocatorError> allocate(usize amount);
    };
    provided {
        bool is_empty() { return this.len() == 0; };
    };
};
```

| Block trait | Meaning |
|---|---|
| `required` | The member must exist on the type. Declaration only. |
| `defined` | The member must not exist; the extension defines it. It cannot be overridden. |
| `provided` | The member may exist; this is the default. |
| `public` | Marks everything inside `pub`. |

- Block traits are written without a colon, end with `;`, and work in modules, namespaces, types and extensions.
- `extend Foo by Bar;` applies `Bar` to `Foo`. It never creates a type. For templates of the same name, parameters are deduced. Order does not matter.
- There is no explicit conformance declaration. A requirement is met by the same signature or an implicitly equivalent one.
- Extensions may extend extensions. They carry functions only.
- A member defined twice by different extensions is an error, which may be demoted to let one overwrite. Extension members cannot be overloaded.
- An extension is visible separately from the type it extends.

### 6.2 Dynamic dispatch

`Bar*`, where `Bar` is an extension, is a data pointer and a vtable built at conversion. Object-embedded vtables with `extends` are **(planned)**. Multiple inheritance is not needed. Partial types for open-set polymorphism (`Component*` as a safe `void*`) are **(open)**.

### 6.3 Templates and bounds

- Templates follow C++: `template <type T, usize N>`, used as `Foo<u32, 4>`. `type` is an expression yielding a type; `typename` is invalid.
- A bound is an extension: `<T: Ordered>`. `<T: Ordered + Other>` requires both. An identical requirement is satisfied once; conflicting requirements are an error.
- `Self` names the implementing type. Value conditions use `where` with a comptime `bool`.
- A method or operator of a generic type may carry a `where` condition after the parameter list and before `safe`, as in `explicit operator T&() where { T != E && T != bool } safe { ... };`. The condition is written in braces because it is code that gets executed. It is a comptime `bool` over the template parameters and other comptime constants, and types compare with `==` and `!=`.
- The condition is evaluated for each instantiation. If it is false, the member does not exist there, and using it is an error that names the condition. The body of an absent member is parsed but not type-checked for that instantiation.
- Generics in `safe` code are checked before instantiation.

```xpp
extension Ordered {
    required {
        bool operator<(const Self& other);
    };
};

T max<T: Ordered>(T a, T b) safe {
    if (a < b) { return b; };
    return a;
};
```

### 6.4 Type functions

A `comptime type` function returns a type and may be used in type positions. It is PascalCase and called without `()` there. It may appear in a `required` block, and its name may be used by later signatures of that block.

```xpp
comptime type GetFirstType<Ts: type[]>() {
    return Ts[0];
};

u32 first(GetFirstType<u32, f64> value) { return value; };
```

## 7. Functions and lambdas

### 7.1 Functions

- Functions are C++ style and may be overloaded.
- `lax` and `comptime` precede a function. `safe` follows the parameter list.
- `main` is the entry function and the only name set in stone.
- Default values are allowed on comptime parameters only, reading only earlier parameters: `<Fs: Filesystem(std::Filesystem)>`. Use overloading for runtime defaults.
- `prepend x by {...};` and `append x by {...};` paste a call at the start or end of `x`, without access to its internals **(speculative)**.

### 7.2 Lambdas

```xpp
u32(u32) f = [](u32 x) { return x * 2; };
u32{u32} g = [&k](u32 x) { return x + k; };
```

- `[b]` captures a copy, `[&k]` a reference, `[move(s)]` takes ownership. No capture list means no captures.
- A function pointer accepts only lambdas with no runtime captures.
- A capturing lambda borrows its captures and never allocates. Returning one that needs its own data takes an explicit struct or library box.
- A function receiving a lambda must assume a call may invalidate anything the lambda can reach, unless a `keeps` clause says otherwise.

## 8. Expressions and statements

### 8.1 Evaluation

- Evaluation order is left to right.
- Integer overflow traps. Wrapping uses explicit functions, whose names are **(open)**.
- There is no implicit truthiness. Conditions, including the ternary's, are `bool`, or a type that declares `implicit operator bool`. That conversion gives a `bool` and does not chain into further conversions.
- For `Option<bool>` or `Result<bool, E>`, a condition tests whether there is a value, not what the value is.

### 8.2 Control flow

- `if` / `else if` / `else`, `for (init; cond; step)`, `while`, `loop`, `foreach x in y`, `switch`, `goto`, `break`, `continue`. Parentheses around conditions are optional. Increment, decrement and compound assignment exist.
- For inline `if`, the parentheses around a condition and the braces around a body are each optional. The C and Rust styles mix freely: `if true return 1;`, `if (ready) return 1;`, `if ready { return 1; };` and `if (ready) { return 1; };` are all valid.
- A condition that spans several lines requires parentheses. A body that spans several lines requires braces. If a condition without parentheses followed by a body without braces could be split in more than one way, it is an error; add parentheses or braces to choose the split.
- `break;` leaves the innermost loop or switch. `break(n);` leaves `n` scopes.
- `switch` has no fallthrough. `goto` targets labels (`label name:`), case tags or `default`.
- `cond ? a : b` is the ternary; both arms have one type. A `?` followed later by `:` is the ternary, a bare `x?` forwards an error.
- After an `if` that always leaves when a value is a variant, the else path knows the value is not that variant. Where a value is known to be one variant, its fields are read directly without `as`.
- A bare `{ }` block statement is produced only by `else`.

### 8.3 Block values

`if` yields values as in Rust. A `return` inside a block yields the block's value only if the block is used or marked `discard`; otherwise it applies one level out, repeating. `discard` uses the value and destroys it at once. A bare `if` needs no `discard`. A separate keyword instead of `return` would be acceptable **(open)**.

Implementation reading (open detail): `discard` takes an expression, including a block: `discard x;` or `discard { ... };`.

### 8.4 Iteration

`foreach x in y` calls `y.iter()`, then `next()` until it returns `Option::Empty`.

```xpp
extension Iterator {
    required {
        comptime type Item;
        Option<Item> next();
    };
};
```

The iterator holds a reference, so changing the container inside the loop is rejected unless proven safe. Generators with `yield` are **(open)**.

Implementation reading (open details): the `Option` is the optional type of amendment 005 (`Value` carries the item, `Empty` ends the loop); `iter()` is called once, and `next()` is called once per item including the final empty call. The array form `foreach x in array` is kept.

### 8.5 defer

`defer` runs a block at scope exit. It may follow any statement, keeping setup beside cleanup. After `?`, it is registered only if the statement succeeded.

```xpp
lock.acquire() defer { lock.release(); };
File file = open("a.txt")? defer { file.close(); };
FILE* f = fopen("a.txt", "r") defer { if (f != null) { fclose(f); }; };
```

Implementation reading (open details): defer blocks in one scope run in reverse registration order, and a standalone `defer { ... };` registers at that point.

## 9. Operators and literals

- Operators are C-like, plus `..`, `operator.` and `operator->`. `%` is modulus.
- Every C++ operator that exists in X++ can be overloaded, plus `=>` and literal suffixes. Which of `<=>`, `.*`, `->*`, comma, postfix `++`/`--`, shifts, `::`, `sizeof`/`alignof`/`typeid` and the four casts exist is **(open)**.
- `..` is overloadable and comptime: `0..10` is `u32(0).operator..(10)`. The end is exclusive. It binds just above assignment.
- `operator.` is the last fallback, used only when a member is not visible at compile time. It never hides a member, and yields the dynamic type `Var`. Runtime reflection is an ordinary library extension built on it **(planned)**.

A literal suffix is an operator named by the suffix, templated on the literal's type. Built-ins such as `u64` exist.

```xpp
Duration operator "ms"<T: type>(T num) {
    return Duration::from_ms(num);
};

Duration delay = 10ms;
```

## 10. Error handling

X++ has no exceptions. Errors are values in `Result`, a library `enum struct`.

| Form | Meaning |
|---|---|
| `x?` | Forward the error to the caller |
| `x!` | Trap on error |
| `x?!` | Assert, with proof, that there is no error |

```xpp
Result<u32, MathError> divide(u32 a, u32 b) {
    if (b == 0) { return Error(MathError::DivideByZero); };
    return Value(a / b);
};
```

- `Result` and `Option` are library `enum struct`s in `libAether::TL`. Extraction returns a reference; taking an owning value out needs `copy` or `move` under the usual ownership rules.
- The set of errors a function can return is inferred per function. The details are in separate specifications.
- Conversion between error types on `?` is **(open)**.
- Whether `r[i]` on a `Result` errors, traps or returns a `Result` is **(open)**.

## 11. Ownership and references

These rules apply in `safe` code. The guiding principle is **prove first, restrict only where the proof fails**.

### 11.1 Ownership

- Each value has one owner and is destroyed once.
- Passing on an owning value takes `move(x)` or `copy(x)`.
- A moved or possibly moved value is dead until assigned again.
- Moving out through a reference requires a proven refill on every exit, including `?`, before any trap can run destructors.

```xpp
String s = String::from("hi");
String t = s;               // error: write move(s) or copy(s)
String u = move(s);         // ok
```

### 11.2 References

- Several references may read and write the same value.
- A reference lives until its last use, counting destructors that read it, and must not outlive its target.
- Freeing, moving, reallocating or changing a variant under a live reference is rejected unless proven harmless.
- Separate fields are known to be distinct. Where two indexes or references must differ, it must be proven.

```xpp
u32& first = list[0];
list.push(4);               // error unless proven not to reallocate
first = 9;
```

### 11.3 Returned references

X++ has no lifetime syntax.

- The compiler infers which parameters a returned reference may come from. None may be invalidated while the result is live.
- `from(a)` narrows or fixes the source. With no body and no `from`, all reference parameters are assumed.
- A value holding a reference, including a capturing lambda, counts as a reference.

```xpp
const u32& pick(const u32& value, const u32& hint) from(value) safe {
    return value;
};
```

### 11.4 Heap and raw memory

- `new (ptr) T(x)` constructs in place and `destroy(ptr)` destroys in place. Plain assignment into raw memory would first destroy its old contents.
- Allocation goes through an `Allocator` extension. Owning types such as `Box<T>` are library types.
- There is no built-in `delete`.
- Pointer syntax and rules, including pointer-to-reference forms and reference fields, are **(open)**.

## 12. Safety

Safety is opt-in and local.

- `void f() safe { ... };` is a safe function. `void f() { safe { ... }; };` is a lax function containing a safe block.
- `safe { ... }` may also surround declarations in a module, namespace or type. Every function, method and operator declared inside it is safe, including those in nested types. The block does not introduce a scope or change names; a function marked `lax` inside it stays lax.
- Safe code calls only safe functions and uses safe types, except inside `lax proof`.
- Raw pointers may be held and compared, not dereferenced, outside `lax proof`.
- There are no unsynchronised mutable globals.
- Reads require initialisation on every path. Indexing is bounds-checked. A narrowed variant cannot change while relied on.
- Lax callers must pass valid values. A value moved into safe code must have no leftover pointers to it.
- `safe` and `pub` code is always checked, even if unused.
- `#demote` is not allowed in safe code. `#promote` always is.

**The promise:** if lax callers pass valid values and every `lax proof` is correct, safe code has no use-after-free, double free, out-of-bounds access, uninitialised read or data race. Leaks, deadlocks and traps remain possible.

### 12.1 lax proof

```xpp
safe {
    lax proof("caller guarantees the buffer is valid") {
        read(buffer, len);
    };
};
```

It trusts prover clauses and permits lax calls and raw dereferences. Value clauses are still checked at runtime in release builds. Reference, thread and pointer guarantees cannot be checked and are the author's responsibility. It warns with `xpp-lax-proof`, or `xpp-redundant-lax-proof` when unnecessary.

## 13. Contracts and proving

### 13.1 Clause form

```
§num type "title": { code };
```

- The number is required and may be dotted. It is not a floating-point value: `3.1` and `3.10` differ.
- The title is an optional description.
- Clauses come first in a function body.

| Type | Written on | Meaning | If unproven |
|---|---|---|---|
| `start` | functions | True on entry | Runtime check |
| `end` | functions | True on return | Runtime check |
| `inv` | types | True for every value | Runtime check |
| `keeps` | functions | These references stay valid | Compile error |
| `guards` | types | This lock protects this data | Compile error |

- `#res` is the return value. `#beg(expr)` is the value of `expr` on entry, intended for cheaply copied values.

```xpp
void push(T value) {
    §1 end "adds one element": { this.len() == #beg(this.len()) + 1 };
    §2 keeps: { this.items if this.len() < this.capacity() };
    // ...
};

class Counter {
    SpinLock lock;
    u32 value = 0;
    §1 guards: { lock protects value };
};
```

### 13.2 Proving

- Conditions, assignments and callee clauses give the prover facts. A write through a reference drops facts about everything it might alias.
- In safe code, `end`, `keeps` and `guards` are proven against the body. `keeps` is inferred from bodies and written on public or bodyless interfaces.
- Invariants are checked after construction and after each public method that can write, including early returns. Private methods may break them temporarily, but they must hold before `this` reaches outside code. Covered fields should be private.
- How the prover reads invariants is **(open)**.

## 14. Concurrency

- Threads are strict: many readers or one writer.
- A thread owns what it receives. Borrowing requires a scope that joins the thread first.
- Shared mutation goes through `Mutex`, `Atomic` or a user type proven thread-safe from its fields or `guards`. Only thread-safe types cross threads.
- A lambda's type must state thread safety, proven where the lambda is created. The syntax is **(open)**.
- Only sequentially consistent atomics exist. Weaker orderings, binding lock-order declarations to locks, thread creation and the memory model are **(open)**.

## 15. Comptime

### 15.1 Model

- The whole language supports comptime. Only trivial expressions are evaluated at compile time unprompted; a function is forced by marking its declaration `comptime`.
- `comptime` may be written in front of a call statement, which forces that call to run at compile time. All its arguments must be known then, otherwise it is an error. `comptime(n)` selects a layer.
- Non-trivial work such as I/O is runtime unless marked `comptime`.
- `comptime` may mark functions, types and variables, including members.
- Comptime code is compiled and run, not interpreted. Its output goes to the compiler output, and its failure is a compile error.
- Comptime code is arbitrary execution. It sees visible constants and its arguments, not the whole AST.
- It may return tokens, source text or any defined type, or emit further comptime calls handled in a later pass. `emit`, the syntax-emitting counterpart of `return`, writes template text into the program as code.
- Inside an `emit` template, `${ expr }` is a comptime hole: the expression is evaluated in the macro's own scope at compile time and its value is replaced by text before the template is parsed. `$$` writes one literal `$`, and a `$` not followed by `{` stays as written. Holes re-evaluate on each execution and may sit inside identifiers. A hole that is not comptime-known or that traps is a compile error at the hole. See amendment 011 for the value-to-text rules.

```xpp
comptime u32 fact(u32 n) {
    if (n <= 1) { return 1; };
    return n * fact(n - 1);
};

comptime(1) u32 SIZE = fact(4);
```

### 15.2 Layers

- `comptime(-1)` is runtime. `comptime(0)` is layer 1, `comptime(1)` layer 2. Bare `comptime` is `comptime(1)`. There are at most 254 layers.
- Layers order execution, not access. Calls of one layer run in sequence. Within a function, higher layers run first.
- A nested comptime call is a temporary sub-root, ordered independently.
- A higher layer may call a lower one without cycles, but cannot read its values.
- A comptime variable is visible to its own layer and lower-numbered ones. Mutable comptime state requires a container marked with the pass that may mutate it.
- `comptime("function_name")` orders a function after another has been called, within its own subtree.
- Comptime calls resolve recursively before generation continues. Cycles show as recursion exhaustion, with a configurable warning.

```xpp
assert(n > 0, "n must be positive");                    // at run time
comptime assert(SIZE % 4 == 0, "SIZE must align");      // at compile time
comptime(2) assert(ready, "tables must be generated");  // in a given layer
```

#### Trapping

These are provided by `Aether::Core`. A trap at compile time is a compile error.

| Function | Behaviour |
|---|---|
| `trap("msg")` | Always traps |
| `assert(cond, "msg")` | Traps if `cond` is false, in release builds too |
| `todo("msg")` | Traps, and the compiler warns that it remains |
| `unreachable("msg")` | Traps unless proven never reached. Never undefined behaviour |

After `assert(cond, ...)` the prover may treat `cond` as a fact.

`trap`, `todo` and `unreachable` never return, so no `return` is needed after them. How a user function declares this is **(open)**.

### 15.3 lax comptime

Calling a comptime function with runtime arguments is an error, unless it is `lax comptime`; then such calls run at runtime and constant calls at compile time.

### 15.4 Queries

A compiler API answers questions about resolved types, fields, extension members, size and layout.

## 16. Macros and APEX

- Prefer comptime functions. A macro is only for when token text is the point.
- An `emit` template supports value interpolation with `${ expr }` holes (amendment 011): the hole expression is evaluated in the macro's own scope at compile time, becomes text, and is parsed with the rest of the template; `$$` escapes to `$`.
- `my_comptime(:$mySymbol)` passes the entire symbol, such as a whole function.
- The intended style is APEX patterns in, with bindings becoming typed parameters, and `quote!`-style templates out. Raw AST construction is a rare escape hatch.
- Parameters `__str_in` and `__ast_in` converting call contents automatically are **(speculative)**.

**APEX** is a PEG-like parsing language and library, not an AST transformer. It is meant to work on any input (text, tokens, AST) through a generic combinator core with pluggable matchers. Axioms are supplied by the context and its descendants. Match identifiers are written `<!num:u64>`. It lives in its own file in `libAether`. Its full specification is separate.

## 17. Modules and projects

### 17.1 Modules and namespaces

- A file is a module. All code lives in a module.
- `module name {...};` is opaque: like a class that is not a data type and can only be `use`d. Modules nest.
- `namespace name {...}` is transparent: its contents are indexed at the enclosing level, and namespaces of the same name merge. Its contents are all public.
- Identical full paths of types or modules are an error, as are clashing members in merged namespaces. Modify modules through `extend`.
- Items are private unless `pub`.
- `using` creates file-local aliases, also for comptime constants.

### 17.2 Loading

- `use foo;` registers a module. It is searched for in included files on first use; an unused `use` loads nothing.
- No folder layout is imposed.

### 17.3 Exports

`export <path>;` re-exports a module or namespace.

- The target must be visible and either `pub` or the file's root.
- A re-export carries the target's `pub` items and re-exports, transitively. Private items never travel. Cycles are allowed.
- A file that exports without an implicit root module must mark its root:

```xpp
export module myRoot {
    @static_root: true;
};
```

- The checker, backends, indexer and language server must agree on the exported view.
- An alias form `export a as b;` and the exact diagnostics are **(open)**.

### 17.4 Attributes

Attributes configure a module or a type: `@name: value;`.

| Attribute | Meaning |
|---|---|
| `@static_root: true;` | This module is the file's root; everything outside it is removed |
| `@static_include: [...]` | Literal list of files, no comptime; runs first |
| `@include: expr;` | Any comptime list of strings |
| `@xpp_std: 2026;` | Language version |
| `@generator: ...;` | Selects the backend |
| `@print: "...";` | Prints during compilation |

Module settings use `@name: value;`. Item hints use `#name` or `#name(args)` before the item; arguments must be literals where the hint affects what is built. An unknown hint or wrong arguments is an error. Known item hints are `#packed` on a struct, `#test` (with optional test name and precondition list) on a test function, `#pure` on an `extern("C")` declaration and `#reads("path", ...)` on a test. `#promote(x)` and `#demote(x)` are diagnostic directives.
| `@libAether`, `@libAetherCore`, `@libAetherC` | Bring in libraries |
| `@c_include`, `@c_link` | C headers and libraries |
| `@force_parse: true;` | Parse this module or type and all nested items fully |

Configuration follows the topmost parent, or the common non-conflicting settings of all importers. Conflicting core settings fail the build. Auxiliary settings are not inherited. A module without configuration inherits from its parent or importer. `@force_parse: true;` is recursive: every child and nested item is parsed in full, regardless of whether anything reaches it.

### 17.5 Project files

| File | Status | Meaning |
|---|---|---|
| `lib.xpp` | Meaningful | Marks a library; holds literal metadata, optional code, routing and tasks |
| `app.xpp` | Meaningful, optional | Marks an application; holds literal metadata, optional code, tasks and `@entry` |
| `main.xpp` | Convention | The default entry file |
| `build.xpp` | Convention | Build setup, usually included statically |

Without `app.xpp`, an application is built from `main.xpp`. The module names `App` (the executable module) and `Aether` (the standard library) are reserved **(planned)**.

A library is a set of modules. A dynamic library is produced through the C-compatible ABI with module attributes, exported symbols being marked on the symbols.

## 18. Compilation and execution

### 18.1 Parsing

1. **Prescan:** collect namespaces and top-level symbols (names, kinds, structure) from token ranges. This table tells declarations from expressions.
2. **Lazy parse:** start at `main` and parse only what is reached. Unreached lax, private code is never parsed. `safe` and `pub` code is always checked, and `@force_parse: true;` in a module or type setting disables laziness recursively into nested items.

Globals are not compile roots. Names resolve as in C++, innermost namespace first. Using a type pulls in its extensions. Comptime cycles are **(open)**.

### 18.2 Code generation

**The goal of a build is a native binary**, or a WebAssembly module for that target. C, LLVM IR and similar forms are intermediate steps on the way there.

- **AetherC** is the working and reference backend: it emits C and compiles it with a C compiler.
- **AetherLLVM** and **AetherWASM** are possible future backends.
- Emitting assembly directly is not planned; a mature toolchain produces the machine code.

### 18.3 Execution

- `catpp run` interprets by default. Release and C-backend runs compile first.
- A runtime compiler module is opt-in **(planned)**; its interface is **(open)**.
- Just-in-time compilation is **(open)**.

## 19. C interop, low-level features and libraries

### 19.1 C

```xpp
extern("C") {
    u32 printf(c8* fmt, ...);
};
```

- `extern("C")` only disables name mangling.
- C functions come from **libAetherC**, whose namespace may be omitted. C declarations are typed; verbatim C is not pasted.
- The Cat++ mangling scheme and C ABI details are **(open)**.
- Full C compatibility waits for the self-hosted compiler.

### 19.2 Hardware and layout

- `volatile_load` and `volatile_store` are functions, not qualifiers.
- Inline assembly is allowed only in lax code, on backends that support it.
- `#packed` before a struct controls C layout and packing: fields use no padding and the alignment is 1. A reference to a misaligned packed field is an error in safe code.

### 19.3 Libraries

- `Aether`, `Aether::Core`, `Aether::Generator`, `Aether::Core::Iterator`, `libAetherC`.
- `sizeof` is a comptime function in `Aether::Core`.
- `trap`, `assert`, `todo` and `unreachable` are functions in `Aether::Core`.
- `String`, `String::View`, `Result` and `Option` live in `libAether::TL`.
- `libAether` also covers HTML, URLs, headers, an HTTP client and a simple TCP server.

```xpp
String name = String::from("xpp");
String::View view = name.view();
```

## 20. Command line and tooling

This chapter takes precedence over the rest of the document.

### 20.1 Commands

```
Project   new <name> | init | add <url> <version> | remove | update
Work      run | build | check | test | bench | fmt | lint | clean
Learn     explain <code> | doc | guide [topic]
Tools     task <name> | repl | lsp | version | help [command]
```

- `catpp` alone prints short help.
- `catpp main.xpp` and `catpp run` use the interpreter. Arguments after `--` go to the program. `run --release` or `--backend c` compiles and runs.
- `build` produces an executable. `check` reports all diagnostics and produces nothing.
- `run`, `build`, `check` and `test` use the project's `lib.xpp` or `app.xpp`, or a named file, or else `main.xpp`.
- `task <name>` runs a task listed in the project file.
- `help <command>` shows help for that command: what it does, its arguments and options, and an example. An unknown command name is an error that lists the commands. `help` alone shows the overview.
- `new` and `init` create a git repository and a `.gitignore` for build output. No repository is created inside an existing one, and `--no-git` skips both. `add` and `update` use git to fetch libraries.

### 20.2 Options

`--release`, `--size`, `--backend c`, `--emit tokens,ast,ir,apex,c`, `--single`, `--interp`, `--format human|agent`, `--jobs N`, `--no-cache`, `--report`, `--no-git`.

- `--release` means optimised, with loosened checks outside `safe`. Safe code keeps its checks. Which checks loosen is **(open)**.
- The old flags `-g`, `--run`, `--build`, `--dAST`, `--dToken`, `--dIR`, `--apex-dump`, `--dFormat`, `--opt`, `--opt-size`, `--emit-single` and `--build-report` are removed without aliases. `--use-c` and `--use-ir` are removed once the IR path is trusted.
- Exit codes stay as currently agreed.

### 20.3 Rollout

1. Commands and options for what already works: `run`, `build`, `check`, `explain`, `lsp`, `clean`, `version`, `help`.
2. `new`, `init`, `add`, `remove`, `update`, `task`, with libraries.
3. `test`, `fmt`, `lint`, `doc`, `guide`, `bench`, `repl`, each designed first.

### 20.4 Diagnostics

- Hints start with `#`: `#packed`, `#test`, `#pure` and `#reads` are item hints; `#promote(x)` raises a diagnostic's severity and `#demote(x)` lowers it. A demotion needs a reason.
- Convention warnings for Appendix A are **(planned)**.
- Configuring hints per module is **(open)**.

### 20.5 Tests

Tests are ordinary functions marked with the hint `#test` (optionally `#test("name", ["deps"])`). Test names are unique; preconditions run first and a failed or skipped precondition skips dependents. Passing tests are cached by a key over reachable code, comptime results, compiler version, build options, backend and target; indirect calls count every target. Tests that reach C code, inline assembly, `volatile` or threads always run, except with `#pure` on an `extern("C")` declaration or `#reads("path", ...)` on the test.

### 20.6 Progress, profiling and language server

These two flags are not yet part of the option list in 20.2, and their names may change.

- `--progress` reports the file or module and step (load, hash, cache, lex, parse, analyze, comptime, prove, emit, C compile, link) on stderr, never corrupting `--format agent` output. `--progress=json` is machine-readable.
- `--profile` reports wall time, calls, counts and totals per step, the critical path and slowest files, cheaply enough to leave on. `--profile=json` is machine-readable.
- The language server is written in X++.

## 21. Implementations

- **rXPP** is the Rust prototype that transpiles to C. It is a testbed and its syntax may change.
- **Cat++** (`catpp`) is the modular compiler suite (lexer, parser and generator framework) that replaces rXPP and settles the details. Its goal is to compile itself, written in X++.
- A new language feature comes with a specification, a small showcase project and tests in the same change.

## Appendix A: Style conventions

These are conventions, not rules, and may change.

- PascalCase for types, enums, traits and type functions. snake_case for functions, variables, fields, modules and namespaces.
- No `_t` suffix or Hungarian notation. Booleans read `is_` or `has_`; getters drop `get_`. Abbreviate only common words (`ptr`, `alloc`, `len`, `count`).
- One main type per file, named after it. Includes go at the top.
- Methods live on their type; a free function needs a reason (operator, factory, or it cannot live on the type).
- No space inside `(` `)` or `<` `>`. One space after `,` and `:`, around binary operators and before `{`.
- Doc comments open with `/**` on its own line, continue with ` * ` and close with `*/`. The first sentence says what the item does. Comments explain why.

## Appendix B: Open questions

**Language**
- Payload binding; generators; discriminated unions; the optional-member type.
- Names of the wrapping functions; error conversion on `?`; indexing a `Result`.
- Pointer syntax and rules.
- Which C++ operators exist.
- A separate block-value keyword; the exact semantics of `emit`.
- `c8` compression; partial types and `Component*`.

**Safety and concurrency**
- How the prover reads invariants.
- Thread creation, the memory model, weaker atomics, lock-order binding, thread safety in lambda types.

**Comptime and APEX**
- Cycles; comptime values as types; comptime on types and members; mutable comptime state; module initialisation functions.
- APEX gaps, including the type of `apex::Conf.axioms`.

**Toolchain**
- Release-mode checks; JIT; the runtime compiler interface; name mangling and C ABI.
- How `#reads` is checked against what a test actually opens; how `#pure` covers the standard library's own C calls; progress and profiling flag names; `export` aliases and diagnostics.

**Implementation items**
- Destructor cleanup on `?` and contract returns must be fixed before IR lowering.
- `foreach`, `break(n)` and `goto` must match AetherC on every execution path.
- Also pending: callee-clause lookup, runtime size, the emitter design, per-module interface headers, the IR starting point and language-server follow-ups.
# Amendment 004: Traps and comptime calls

**Amends:** section 15.1 (comptime) and section 19.3 (libraries). Where they disagree, this amendment applies.

## Comptime call statements

`comptime` may be written in front of a call statement, which forces that call to run at compile time. All its arguments must be known then, otherwise it is an error. `comptime(n)` selects a layer. This replaces the rule that `comptime` is never written at a call site.

```xpp
assert(n > 0, "n must be positive");                    // at run time
comptime assert(SIZE % 4 == 0, "SIZE must align");      // at compile time
comptime(2) assert(ready, "tables must be generated");  // in a given layer
```

## Trapping

These are provided by `Aether::Core`. A trap at compile time is a compile error.

| Function | Behaviour |
|---|---|
| `trap("msg")` | Always traps |
| `assert(cond, "msg")` | Traps if `cond` is false, in release builds too |
| `todo("msg")` | Traps, and the compiler warns that it remains |
| `unreachable("msg")` | Traps unless proven never reached. Never undefined behaviour |

After `assert(cond, ...)` the prover may treat `cond` as a fact.

## Functions that never return

`trap`, `todo` and `unreachable` never return, so no `return` is needed after them. How a user function declares this is **(open)**.

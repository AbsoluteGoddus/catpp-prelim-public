# Amendment 017: Rvalue references `T&&`

**Amends:** section 3.4 (values, pointers, and references) and section 11 (ownership and references). Where they disagree, this amendment applies.

`T&&` is an rvalue reference. A parameter of type `T&&` takes ownership of the argument, and the caller must write `move(...)` at the call site.

```xpp
Result<H, E> reallocate(H&& handle);

H old = H(16);
Result<H, E> r = reallocate(move(old));   // old is moved here
// old is dead here until assigned again
```

Rules:

- A `T&&` parameter accepts only an argument written with `move(x)`, or a temporary. Passing a plain owning value is a compile error: write `move(old)`.
- The move is never inferred. It stays written at the call site for readability, in `safe` too.
- The argument must be an owning value of type `T`, or a temporary. A dead or possibly moved value is a compile error. A reference or pointer is not accepted.
- After the call, the caller's argument is dead: reading it or moving it again is a compile error until it is assigned again. This is the same rule as `move(x)` in section 11.1.
- Inside the function the parameter is an owning value like any other local. The function destroys it at scope exit, or moves it on with `move(x)`, `copy(x)`, or another `T&&` call.
- Creating, returning or storing a `T&&` other than as a parameter is not part of this amendment.
- A type with a destructor still needs `Moveable` before it can be moved.
- The choice between `T&`, `const T&` and `T&&` overloads of the same name is **(open)**.

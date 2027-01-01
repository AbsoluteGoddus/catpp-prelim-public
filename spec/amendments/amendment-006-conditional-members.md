# Amendment 006: Conditional members

**Amends:** sections 5 (structured types) and 6 (extensions and generics).

A method or operator of a generic type may carry a `where` condition. It is written after the parameter list and before `safe`.

```xpp
explicit operator T&() where { T != E && T != bool } safe {
    return this.value();
};
```

- The condition is written in braces, because it is code that gets executed. The same form applies to `where` on generic bounds, as in `<N: usize> where { N > 0 }`.
- The condition is a comptime `bool` over the template parameters and other comptime constants.
- It is evaluated for each instantiation. If it is false, the member does not exist there, and using it is an error that names the condition.
- Types can be compared with `==` and `!=` in the condition.
- The body of an absent member is parsed but not type-checked for that instantiation.

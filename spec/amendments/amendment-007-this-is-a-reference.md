# Amendment 007: `this` is a reference

**Amends:** section 5.1, and every example that uses `this` as a pointer.

`this` is a reference to the object, not a pointer.

```xpp
this.val = 1;            // was this.val
Counter& same = this;    // was *this
Counter* raw = &this;    // the address, when a pointer is needed
```

- Members are accessed with `.`.
- Comparing `this` compares the value. Compare addresses with `&this == &other`.
- It follows the reference rules of section 11, so it can be used in safe code.
- `using this;` is unchanged.

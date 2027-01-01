# Amendment 008: `safe` blocks around declarations

**Amends:** section 12 (safety).

A `safe` block may surround declarations. Every function, method and operator declared inside it is safe, including those in nested types.

```xpp
safe {
    enum struct Flag {
        On { };
        Off { };

        bool is_on() { return this == Flag::On; };   // safe
    };
};
```

- The block does not introduce a scope or change names.
- A function marked `lax` inside it stays lax.
- It may be used in modules, namespaces and types.

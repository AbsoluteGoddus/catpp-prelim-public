# Amendment 018: Required constructors in extensions

**Amends:** section 6.1 (extensions) and section 6.3 (templates and bounds), together with section 5.2 (construction). Where they disagree, this amendment applies.

A `required` block may require a constructor. It is written as a normal constructor signature with `Self` as the type name:

```xpp
extension Sized {
    required {
        Self(usize size);
    };
};
```

Rules:

- The signature has no return type, the same as a constructor in a type. The name is `Self`.
- `Self` in a `required` block of an extension names the implementing type, as it does everywhere else in an extension.
- The implementing type satisfies the requirement when it has a constructor with the same parameter list. The constructor may be declared in the type itself, or provided by another extension.
- A type that lacks the required constructor fails the requirement the same way a missing required method does.
- A required constructor takes no body. A `required` constructor with a body is an error.
- Everything else about `required` members applies: the requirement is checked for the type the extension is applied to, through `extend Foo by Bar;` or through a bound `<T: Bar>`.

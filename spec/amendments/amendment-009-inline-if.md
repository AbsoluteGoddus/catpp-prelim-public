# Amendment 009: Inline `if`

**Amends:** section 8.2 (control flow).

The parentheses around a condition and the braces around a body are each optional. The C style and the Rust style may be mixed freely.

```xpp
if true return 1;                 // neither
if (ready) return 1;              // C style condition, no braces
if ready { return 1; };           // Rust style
if (ready) { return 1; };         // both
```

- A condition that spans several lines requires parentheses.
- A body that spans several lines requires braces.
- If a condition without parentheses followed by a body without braces could be split in more than one way, it is an error.

```xpp
if x -count += 1;                 // error: "x - count" or "-count += 1"?
if (x) -count += 1;               // ok
```

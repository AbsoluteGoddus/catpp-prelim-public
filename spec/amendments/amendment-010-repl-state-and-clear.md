# Amendment 010: REPL state and `:clear`

**Amends:** section 20 (command line and tooling, the `repl` command). Where they disagree, this amendment applies.

## Bindings that live across lines

A value declared in the repl survives for the following lines of the same session. This is a requirement on the interpreter session, not only on the CLI.

```xpp
> u32 a = 0;
> a += 1;
> a
1
```

- A declaration on one line is in scope on every later line of the session, with the same rules it would have inside one function body. It can be read, written, passed by reference and taken by address like any other local.
- The type is the one written or inferred on the declaring line. Later lines use that type; no new inference runs.
- Declaring a name that is already alive in the session is an error. A later declaration never shadows an earlier one.
- Globals and functions from the base program stay visible, and changes to globals persist, as before.
- A runtime error on one line changes nothing. The session keeps the bindings it had before the failing line. A declaration in a failing line is not added.
- Bindings live until the session ends (`:quit`, `:q` or end of input).

## `:clear`

`:clear` clears the terminal screen and continues the session.

- It removes nothing from the session. Every binding and global stays alive.
- It clears the whole screen, and leaves the cursor at the top left.
- It works on a normal terminal. Where the output is not a terminal, it prints nothing and does nothing; it never errors.
- `:help` lists `:clear` next to `:help` and `:quit`.

## Open

- A `:reset` or `:bindings` command to drop state or list what is bound. Not part of this amendment.

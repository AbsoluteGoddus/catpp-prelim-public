# `export` re-exports

Status: implemented (2026-12-29).

## Meaning

`export <path>;` inside a module re-exports a visible module or namespace
`<path>`. The target must be marked `pub` and must be a module or namespace.
The exported view is available under the exporting module's path:

```xpp
export module lib { @static_root: true; export libAether::memory; };
```

A caller can then use `lib::memory::c::seven()` for a `pub` item
`libAether::memory::c::seven`.

## Rules

1. `export` carries the target's `pub` items and the target's own exports,
   transitively. Declaration order does not matter.
2. Private items never travel. A non-`pub` item, and a non-`pub` target module
   or namespace, are not reachable through the exported path.
3. Cycles between exports are allowed.
4. `export module Name { ... };` marks the module `pub` so another file can
   export it.
5. A file that uses `export` and has a `@static_root` module must mark that
   module with `export`: `export module myRoot { @static_root: true; ... };`.
   Without that, the file has no exported root for its re-exports.
6. An `export` target that is missing, is not a module or namespace, or is not
   `pub` is a compile error `E4046` with a help line.
7. `export` is not an alias form; `export foo as bar;` is not part of this
   feature. `using` stays file-local and does not export.
8. The checker, the AetherC backend, the interpreter, the indexer and the LSP
   resolve the same exported view.

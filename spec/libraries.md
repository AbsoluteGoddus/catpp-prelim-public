# Libraries

Design decided 2026-12-30. Updated for
`spec/amendments/amendment-001-project-files-and-libraries.md`.
Not a description of what Cat++ implements.

## What a library is
A library is a folder with `lib.xpp` at its root. A dynamic library is
produced through the C-compatible ABI with module attributes, exported
symbols being marked on the symbols.

`lib.xpp` and `app.xpp` share one shape: literal metadata first, then
optional code. Tools can read and rewrite the metadata without running code.

```xpp
@name: "libMath";
@version: "1.2.0";
@xpp_std: 2026;
@deps: [
    // name, exact version, git url, commit
    { "libAether", "0.4.0", "<git url>", "<commit hash>" },
];
@c_link: ["m"];

comptime str[] route(xpp::Include inc) {
    return ["TL/tl.xpp"];
};

namespace tasks {
    pub void gen_tables() { /* ... */ };
};
```

- `@name`, `@version`, `@deps` and `@c_link` are literal metadata.
- `@xpp_std` is ignored for now: accept it and do not use it.
- `app.xpp` may set `@entry` (default `"main.xpp"`). It has no `route`.
- Each `pub` function in `namespace tasks` is a task, run with
  `catpp task <name>`.
- Each library lists its own dependencies with commits, so no lockfile is
  needed.
- Using versioned libraries requires `app.xpp` or `lib.xpp`.

## Including
```
@static_include: ["@libAether", "@libAether::TL", "@libMath->linear"];
```
The first part is the library name. Separators: `.`, `:`, `::`, `->`, `/`,
`:/`, `//`, longest match first.

A route function is comptime, gets the parts from the name onward and the
separators used, and returns paths relative to the library folder:

```
comptime str[] route(xpp::Include inc) {
    // "@libAether:/TL": inc.parts = ["libAether", "TL"], inc.separators = [":/"]
    return ["TL/tl.xpp"];
};
```
- It is pure: no network, no file access, no paths outside the library folder.
- Without one, `@lib` means `lib/<name>.xpp` in the library, and `@lib:TL` means
  `TL.xpp` or else `TL/TL.xpp`.
- Each file is included once. Files may bring their own `@c_include` and
  `@c_link`.

## Finding
Layout is `<root>/<name>/<version>/`. Roots, in order:
1. the project's `libs/` (only for overrides),
2. each folder in `CATPP_LIBS`,
3. the global store: `libs/` next to the compiler (e.g. `C:/path/to/libs`).

The same name and version in two roots: the first wins, with a warning naming
both.

## Versions
- Exact versions only, pinned in `@deps` in the project's `app.xpp` or
  `lib.xpp`. Include strings carry none.
- The single build uses one version of a library. A conflict is an error.

## Downloading
`catpp add <git url> <version>` fetches into the global store, or the project's
`libs/` with `--local`, and records the commit in the `@deps` entry
`{ "name", "version", "<git url>", "<commit hash>" }` in the project file.
A build never touches the network and never downloads.

## Implemented
- `libAether` is a versioned library at `libs/libAether/0.4.0/`, pinned in the
  root `app.xpp`; includes use the `@libAether` forms through the loader.

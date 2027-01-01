# Amendment 001: Project files and libraries

**Amends:** section 17 (Modules and projects). Where the two disagree, this amendment applies; the command line chapter still takes precedence over both.

A library is a folder with `lib.xpp` at its root. A dynamic library is produced through the C-compatible ABI with module attributes, exported symbols being marked on the symbols. `lib.xpp` and `app.xpp` hold a name, version and dependencies in addition to what section 17.5 lists.

## Project file contents

`lib.xpp` and `app.xpp` share one shape: literal metadata, then optional code.

```xpp
@name: "libMath";
@version: "1.2.0";
@xpp_std: 2026;
@deps: [
    // name, exact version (local or headless library)
    { "libMath", "1.2.0" },
    // name, exact version, git url, commit (versioned remote library)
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

- Metadata must be literal, so tools can read and rewrite it without running code.
- `app.xpp` may set `@entry` (default `"main.xpp"`). It has no `route`.
- Each `pub` function in `namespace tasks` is a task, run with `catpp task <name>`.
- Each library lists its own dependencies with commits, so no lockfile is needed.
- A `@deps` entry has either two fields `{ "name", "version" }` for a local or headless library, or four fields `{ "name", "version", "git url", "commit hash" }`. Both forms can be mixed in one list.
- Using versioned libraries requires `app.xpp` or `lib.xpp`.

## Libraries

```xpp
@static_include: ["@libAether", "@libAether::TL", "@libMath->linear"];
```

- The first part is the library name. Separators are `.`, `:`, `::`, `->`, `/`, `:/` and `//`, longest match first.
- `route` receives the parts from the name onward and the separators used, and returns paths relative to the library folder. It is pure: no network, no file access, no paths outside that folder.
- Without `route`, `@lib` means `lib/<name>.xpp`, and `@lib:TL` means `TL.xpp`, or else `TL/TL.xpp`.
- Each file is included once and may bring its own `@c_include` and `@c_link`.
- Libraries are laid out as `<root>/<name>/<version>/`. Roots are searched in order: the project's `libs/` (for overrides), each folder in `CATPP_LIBS`, then `libs/` next to the compiler. A duplicate name and version uses the first and warns.
- Versions are exact and pinned in the project file; include strings carry none. One build uses one version of a library, and a conflict is an error.
- `catpp add <git url> <version>` fetches into the global store, or the project's `libs/` with `--local`, and records the commit. A build never downloads or touches the network.
- `libAether` is a versioned library at `libs/libAether/0.4.0/`, pinned in the root `app.xpp`. Includes use `@libAether`, `@libAether::TL`, `@lib:TL` and `@lib->` forms through the library loader.

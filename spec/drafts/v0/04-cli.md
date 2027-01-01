> Superseded by `spec/cli.md` (task 28). The old flag names below are historical only.

# 04 — Command line

Status: `[agreed]` form is `catpp <!file> -g <!generator> -o <!output_file>`.
Details below are `[proposed]` unless marked.

## Synopsis

```text
catpp <!file> [-g <!generator>] [-o <!output_file>] [--run] [--interp] [--dAST] [--dToken]
```

| Part | Meaning |
|---|---|
| `<!file>` | Input X++ source file. Required. |
| `-g <!generator>` | Selects the backend. Optional. |
| `-o <!output_file>` | Output file path. Optional; default derived from input. |
| `--run` | Run the generated program. Needs a generator. Arguments after `--` go to the program as `argc`/`argv`. |
| `--opt` | Build with C `-O1`. Needs `--run` or `--build`, and `-g AetherC`. Without it, builds use `-O0`. |
| `--build` | Build the generated executable without running it. Needs `-g AetherC`. |
| `--emit-single` | Emit one C file for the whole program (the old output). `CATPP_EMIT=single` also selects it. Default AetherC output is split: one shared header plus one C file per module, cached object files and a link step. |
| `--jobs <N>` / `--jobs=N` | Compile split modules with up to N jobs in parallel. Default is the machine CPU count (`CATPP_BUILD_JOBS` also sets it). A value below 1 is a usage error. |
| `--no-cache` | Disable the parsed-source and object cache. `CATPP_NO_CACHE=1` also disables both; `CATPP_CACHE_DIR` sets the cache folder (default `.catpp/cache`). Source entries are keyed by path and SHA-256 content hash; clean files reuse cached tokens and AST. Object entries are keyed by module C hash, shared header hash (including external `@c_include` header bytes), C compiler name, flags, compiler version and format version. |
| `--interp` | `[proposed, implemented]` Run the program with the AST interpreter (no generator; `-g` with `--interp` is a usage error). Arguments after `--` go to the program. Runtime errors print as `runtime error[R1xxx]` and exit 1. |
| `--dAST` | Write the AST dump. With no `-g`, to the output file; with `-g`, to the side file. |
| `--dToken` | Write the token dump. With no `-g`, to the output file; with `-g`, to the side file. |
| `--dFormat=human\|agent` | Dump view for `--dAST`/`--dToken`. `[proposed]` Default `human`. See `11-formats.md`. |
| `-I <!dir>` | Add a module/include search folder. The standard library `/include` folder is always searched. `[proposed]` |

## Generators

`[agreed]` Generator names:

| Name | Output |
|---|---|
| `AetherC` | C source |
| `AetherLLVM` | LLVM IR (later) |

Generators are detached from the compiler and interpreter. They act only on
the AST.

C output is like X++'s current rXPP C output for now: one `.c` file for the
whole program, default C compiler `gcc`, and the `CC` environment variable
can select another C compiler. `[agreed]`

## Module lookup

A source file brings in other files with `@static_include` (paths relative
to the file that has it). Module names do not need to match file names. The
`libAether` modules are found in the `/include` folder (`01-layout.md`). The
search order for a non-relative include is `[proposed]`: folders from `-I` in
order, then the `/include` folder, then the folder of the root file.

## Run arguments

`[agreed]` `argc`/`argv` are in v0. Everything after the first `--` on the
`catpp` command line is passed to the program: `argc` counts the program
name plus these arguments, and `argv` holds them, with `argv[argc] == null`
(like C). `[proposed]` form.

## Dump views

Each dump has a human view and an agent view (`11-formats.md`). The view flag
spelling is `[open]`; the proposal is `--dFormat=human|agent`, default
`human`.

## Behavior

- **No `-g`:** Catpp does not generate a target. It dumps to the output file.
  With `--dToken`, it writes tokens. With `--dAST`, it writes the AST. With
  both, it writes both in a fixed order with clear section headers.
  With neither, it writes **both** dumps (`[agreed]`).
- **With `-g <generator>`:** run the selected generator. `--dToken`/`--dAST`
  can also be supplied. `[agreed]` Dumps then go to side files, so they never
  mix with the generator output: token dump to `<stem>.tokens.txt`, AST dump
  to `<stem>.ast.txt` (same names as with no `-g`). If both dump flags are
  given, both files are written.
- **`-o` omitted:** derive from the input file name and mode:
  - token dump: `<stem>.tokens.txt`
  - AST dump: `<stem>.ast.txt`
  - `AetherC`: `<stem>.c`
  - `AetherLLVM`: `<stem>.ll`
- **`--run`:** `[agreed]` requires a generator. With no generator, `--run` is a
  usage error (code 2): there is no generated data to run. With `AetherC`, the
  C compiler builds the output and Catpp runs the binary. With other
  generators, run mode is defined by that generator (or an error in v0).
  The program's own exit code is passed through.
- **Errors:** printed to stderr. The output file is not written when
  processing fails.
- **Exit codes:** 0 success, 1 compile or runtime error, 2 usage error, or the
  program's exit code in run mode.

## Dump formats

- **Token dump:** one token per line: index, kind, span (line:col..line:col),
  and value after a tab. Exact format `[open]`.
- **AST dump:** indented tree, one node per line: node kind, span, key fields.
  Stable and readable by diff so tests can compare output. Exact format
  `[open]`.

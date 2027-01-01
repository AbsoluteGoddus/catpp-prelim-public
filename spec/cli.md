# The `catpp` command line

Design decided 2026-12-30. Not a description of what Cat++ implements.

## Commands
```
Project   new <name> | init | add <url> <version> | remove | update
Work      run | build | check | test | bench | fmt | lint | clean
Learn     explain <code> | doc | guide [topic]
Tools     task <name> | repl | lsp | version | help
```
- `catpp` alone prints short help. `catpp help <command>` shows help for that command; an unknown command name is an error that lists the commands. `catpp help` alone shows the overview.
- `catpp main.xpp` and `catpp run` **use the interpreter**. Arguments after `--` go to the program. `run --release` or `--backend c` compiles and runs.
- `build` produces an executable. `check` reports all diagnostics and produces nothing.
- `run`, `build`, `check`, `test` use the project's `app.xpp` (and its `@entry`, default `main.xpp`) or `lib.xpp`, or a named file, or else `main.xpp`.
- `task <name>` runs a `pub` function in `namespace tasks` from `app.xpp` or `lib.xpp`.
- `new` and `init` create a git repository and a `.gitignore` for build output. No repository is created inside an existing one. `--no-git` skips both.
- `add` and `update` use git to fetch libraries. A `publish` that checks for committed work and tags the version without pushing is (speculative).
- Versioned library includes (`@libAether`, `@libAether::TL`, `@lib:TL`, `@lib->`) resolve through the project `app.xpp`/`lib.xpp` `@deps` pins and library roots: project `libs/`, `CATPP_LIBS`, compiler-adjacent `libs/`, and repository `libs/` for development builds.

## Options
`--release`, `--size`, `--backend c`, `--emit tokens,ast,ir,apex,c`, `--single`, `--interp`, `--format human|agent`, `--jobs N`, `--no-cache`, `--report`, `--no-git`.

- `--release` means optimised, with loosened checks outside `safe`. `safe` code keeps its checks.
- Old flags (`-g`, `--run`, `--build`, `--dAST`, `--dToken`, `--dIR`, `--apex-dump`, `--dFormat`, `--opt`, `--opt-size`, `--emit-single`, `--build-report`) are removed, not kept as aliases. `--use-c` and `--use-ir` are removed once the IR path is trusted.
- Exit codes stay as agreed today.

## Steps
1. Subcommands and options for what already works: `run`, `build`, `check`, `explain`, `lsp`, `clean`, `version`, `help`.
2. `new`, `init`, `add`, `remove`, `update`, `task` (with libraries).
3. `test`, `fmt`, `lint`, `doc`, `guide`, `bench`, `repl`, each designed first.

## Step 3 command designs

Chapter 20 names these commands but does not fix their details. The designs
below are the contract used by the implementation. All commands keep exit code
0 for success, 1 for runtime/compile/diagnostic errors, and 2 for usage errors.

### `test [file]`

- Input file resolution is the same as `run`, `build` and `check`: a named
  file wins; otherwise `app.xpp`, `main.xpp`, `lib.xpp` in the current or
  nearest parent project folder. No file is a usage error (2).
- A test is an ordinary top-level function marked with the hint `#test`
  directly before it. The forms are `#test`, `#test("name")`,
  `#test(["dep"])` and `#test("name", ["deps"])`. The name is the string if
  given, otherwise the function name; test names must be unique.
- The list names test preconditions. An unknown name or a cycle is an error.
  Preconditions run first; when one fails or is skipped, its dependents are
  reported as skipped. A cached pass satisfies a precondition.
- Test functions take no parameters and return `i32`: `0` passes, a nonzero
  value fails. A runtime error fails the test. `void` also passes when the
  call completes without a runtime error.
- Passing tests are cached. The cache key covers the test and every function,
  type, constant and clause it can reach, its comptime results, the compiler
  version, build options, backend and target. An indirect call counts every
  possible target. Only passes are cached; failed and skipped tests are tried
  again. `--no-cache` reruns everything.
- A test that can reach C code, inline assembly, `volatile` access or thread
  creation always runs. Exceptions: `#pure` on an `extern("C")` declaration
  claims its result depends only on its arguments, and `#reads("path", ...)`
  on a test declares files whose contents enter the cache key and whose access
  does not force a rerun.
- The runner loads and analyzes the program once, then calls collected tests
  in precondition order in the interpreter session. It prints one line per
  test: `test <name> ... passed`, `failed (<reason>)`, `skipped (<reason>)` or
  `cached`, then `test result: <passed> passed, <failed> failed, <skipped>
  skipped, <cached> cached`.
- No collected tests prints `test: no tests found` and exits 1. Any failed test
  exits 1; all tests passing exits 0. Diagnostics from loading/analysis are
  printed as usual and exit 1.

### `fmt [file]`

- Input file resolution is the same as `test`; no file is a usage error (2).
- Prints the formatted source to stdout. With `-o <file>`, writes it to that
  file instead (the same file may be named to rewrite it in place).
- Formatting is token based: 4-space indentation, lines wrapped at 100
  columns, comments, strings, doc comments and preprocessor lines preserved,
  and idempotent (formatting formatted text changes nothing). It is the same
  formatter used by the language server.
- A read or write failure exits 1. `--format agent` does not change the
  formatted source.

### `lint [file]`

- Input file resolution is the same as `check`. It loads, analyzes and runs
  comptime like `check`, prints all diagnostics through the normal renderer
  (human or agent), and produces no output files and no executable.
- Exits 1 when any error diagnostic is reported, 0 when clean. Usage errors
  keep exit 2.

### `doc [topic]`

- Prints built-in reference topics. With no topic it prints the topic index
  and an overview. Topics: `cli`, `language`, `stdlib`, `libraries`.
- An unknown topic is a usage error (2). Output is plain text and is the same
  under `--format agent`.

### `guide [topic]`

- Prints short task-oriented guides. With no topic it lists the available
  topics. Topics: `hello`, `project`, `tests`, `libraries`, `cli`.
- An unknown topic is a usage error (2). Output is plain text and is the same
  under `--format agent`.

### `bench [file]`

- Input file resolution is the same as `run`. It loads, analyzes and runs the
  program once with the interpreter (arguments after `--` go to the program),
  discards captured program output, and prints `bench: <N> ms` on stdout.
- A compile/runtime error prints the normal diagnostics and exits 1. A
  successful benchmark run exits 0 (the program's own return value does not
  fail the benchmark). No file is a usage error (2).

### `repl [file]`

- Starts a line-based X++ session. With a named file it uses that file as the
  base program; otherwise it uses the project entry file if one is found;
  otherwise it uses an empty base program, so `repl` also works outside a
  project.
- Reads lines from stdin. Empty lines are ignored. `:help` prints the command
  list (including `:clear`), `:quit` or `:q` or end of input exits 0. Any other
  line is evaluated as an X++ expression or statement in the session;
  functions and globals from the base program are available, and assignments
  to globals persist between lines. Program output is written to stdout.
- The session keeps one scope open across lines. A value declared on a line
  remains in scope with the type written or inferred on that line; later lines
  can read it, write it, pass it by reference and take its address. Declaring
  a name that is still live in the session is an error and never shadows.
  Bindings live until the session ends.
- A runtime error on one line changes nothing: existing values keep their old
  values and a declaration on that line is not added.
- `:clear` clears the terminal screen and moves the cursor to the top left. It
  removes nothing from the session. When stdout is not a terminal it prints
  nothing and does nothing.
- An expression line without a trailing `;` prints its value (integer or
  string) on stdout after any captured output. A runtime/parse error prints
  `catpp: error: <message>` on stderr and the session continues; the command
  exits 0 on `:quit`/end of input. Base file load or base diagnostics errors
  exit 1 as usual.

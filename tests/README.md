# Catpp tests

Each test is one folder `tests/<name>/` with:

- `<name>.md` — what the test checks and what it expects (short, simple English).
- `<name>.xpp` — the input source file. More `.xpp` files can sit beside it.
- `cmd` — optional one-line text: the arguments for `catpp`, for example
  `check --emit tokens` or `run --backend c {file} -- a b`. The test runner
  puts the input file at `{file}`, or appends it at the end when `{file}` is
  not present. Default: run the input file with no options.
- `compare_cmd` — optional one-line text: a second command line for the same
  source. The runner requires the same exit code, stdout and stderr as `cmd`.
- `stdin.txt` — optional bytes fed to the standard input of the test command.
- `expected/exit.txt` — optional expected exit code of `catpp` (default 0).
- `expected/stdout.txt` — optional exact expected stdout of `catpp`.
- `expected/stderr.txt` — optional exact expected stderr of `catpp`.
- `expected/files/<file>` — optional output files that `catpp` writes next to
  the input file (for example a token dump, AST dump, or generated `.c`).
  Each one is compared with the file of the same name in the test folder.

All text compares are exact, except that a CRLF line ending counts the same
as LF (so golden files work on Windows and Unix).

## Running

Build catpp and the runner from the repository root:

```sh
./build.sh
```

Then run all tests with the catpp executable:

```sh
build/tester.exe build/catpp.exe tests
```

`build.sh` keeps a cached compiler in `build/catpp.exe`. When the compiler
source is unchanged it rebuilds nothing. When the source changed it uses the
cached `build/catpp.exe` to compile the new source, then runs gcc. rXPP is no
longer part of the build: `build.sh` never calls rXPP. `./build.sh --full`
rebuilds from the current new `build/catpp.exe`. `bash selfhost.sh` checks
that stage 2 and stage 3 C are identical.

Demos: run `bash tests/demos.sh`. The 20 required demos live in `demos/` with
expected outputs in `demos/expected/`; the script compares Catpp output and
exit code against those files. It does not use rXPP.

Run the tests from the repository root: some tests pass `-o tests/<name>/...`
paths, which are relative to the root.

Project commands (`new`, `init`, `add`, `remove`, `update`, `task` and project
file resolution) have a standalone check that uses only a temporary folder and
local bare git repositories: `bash tests/project_commands.sh`. It never touches
the network.

Amendment 001 project files and libraries (`@deps`, `@entry`, library roots,
duplicate/conflict warnings and errors, `route` rules, tasks) have a standalone
check: `bash tests/amendment_commands.sh`.

Step 3 commands (`test`, `fmt`, `lint`, `doc`, `guide`, `bench`, `repl`,
including failure paths) have a standalone check in a temporary folder:
`bash tests/step3_commands.sh`. The compiler suite also has `cli_*` folders
for these commands.

The split-build object cache has a standalone check: `bash tests/cache_ext_include.sh`.
It changes `include/csupport.h` temporarily and checks that all split modules
that include it rebuild, then that restoring the header reuses cached objects
and a warm build runs no gcc or link.

The runner prints `PASS <name>` or `FAIL <name>: <reason>` for each test and a
summary line. Exit code is 1 when any test fails. When the catpp executable
does not exist, all tests count as skipped and the exit code is 0.

Temporary stdout/stderr captures go to `tests/.tester_tmp/` and are deleted
after each test.

## Optimized run builds

Run builds use C `-O0` by default. Add `--release` to build the generated C
with optimisation and loosened checks outside `safe` blocks:

```sh
./build/catpp.exe run --release program.xpp
```

`run --backend c` compiles and runs without `--release`.

![Catpp Logo](xpp.svg)
# Catpp

Catpp is the X++ compiler and interpreter for v0.

This folder is a public snapshot of the Catpp source tree named `28910d52`.
It also holds a ready-to-run headless Windows compiler: `catpp.exe`.
The compiler is the command-line tool only. There is no editor plugin and no
language server in this folder.

## What is included

- `catpp.exe`: Windows x64 compiler console tool, built from Catpp commit
  `01ba2a4`. Size 3,920,202 bytes. SHA-256:
  `e60303afcb13a42cdc39968ae3bc518dc0dee68162e85e292581e3857060b6f7`
- `include/`: C headers (`csupport.h`, `catpp_net_os.h`) and the X++ standard
  sources (`libAether/`, `apex/`). The compiler reads these files when a
  program includes them. They are not embedded in `catpp.exe`.
- `code/`, `demos/`, `tests/`, `spec/`, `stress/`, `bench/`: the source tree
  of the snapshot, with build and test scripts.
- `verify.ps1`: clean-copy check for this folder (see below).

## What is not included

- The LSP server (`xpp-lsp.exe`), the `lsp/` and `analysis/` sources, and any
  editor integration.
- A C compiler. Only native builds need one; see below.
- The snapshot has no logs, editor configs, or absolute paths. `catpp.exe`
  has no debug information and no build-machine paths.

## Requirements

- 64-bit Windows.
- No extra install for dumps and `--interp`.
- For `-g AetherC --build` and `-g AetherC --run`: a C compiler on `PATH`.
  The compiler calls `gcc` by default, or the value of the `CC` environment
  variable. It runs `-std=c11` with `-O0` (or `-O1` with `--opt`) and links
  with `-lws2_32`.
  Tested with MinGW-w64 GCC 16.2.0 (MSYS2 UCRT64, rev 6) on Windows.
  Install MSYS2 and its UCRT64 or MINGW64 GCC, or a MinGW-w64 GCC build, and
  put `gcc.exe` on `PATH`. To use another compiler, set `CC` to its path,   for example `set "CC=C:\path\to\gcc.exe"`.

The C compiler is not shipped in this folder because MinGW GCC is large and
has its own licence terms. Install it separately.

## How to run

Run these commands from this folder (the snapshot root) in PowerShell or
`cmd.exe`. All paths on the command line are relative to the current
directory, so you can also call the tool from any other folder by using a
path to `catpp.exe`.

Write a small example program `hello.xpp` in this folder:

```xpp
@static_include: ["include/libAether/v0.xpp"];

i32 main() {
    libAether::v0::print::print("hello from Catpp\n");
    return 0;
};
```

The include path is relative to the file that has the attribute. If
`hello.xpp` is in another folder, adjust that path.

### Token and AST dumps (no C compiler)

```powershell
.\catpp.exe hello.xpp
```

With no `-g`, Catpp writes `<stem>.tokens.txt` and `<stem>.ast.txt` next to
the input file. Use `--dToken` or `--dAST` to write only one dump.

### Interpreter (no C compiler)

```powershell
.\catpp.exe hello.xpp --interp
```

The interpreter runs the program directly.

### First native build

```powershell
.\catpp.exe hello.xpp -g AetherC --build -o hello.exe
.\hello.exe
```

`--build` writes the executable and does not run it.

### Build and run in one step

```powershell
.\catpp.exe hello.xpp -g AetherC --run -o hello.exe
```

`--run` builds the executable, runs it, and exits with the program's exit
code. Add `--opt` to build with C `-O1` instead of `-O0`.

### Cache and environment variables

AetherC split output is the default: one shared header plus one C file per
module. Build files go to `.catpp\cache\` under the current directory. Set
`CATPP_CACHE_DIR` to use another folder. Use `--no-cache` or
`CATPP_NO_CACHE=1` to turn the cache off. Use `--emit-single` or
`CATPP_EMIT=single` to emit one C file.

- `CC`: C compiler command (default `gcc`).
- `--jobs <N>` or `CATPP_BUILD_JOBS`: limit parallel module compiles.
- `NUMBER_OF_PROCESSORS`: read for the default job count.
- `CATPP_BUILD_TIMING`: print build timing lines to stderr.

Note: generated C output for `@c_include` records the resolved absolute path
of that header for the machine that ran the compiler. Build output and the
`.catpp` folder are made at run time and are not part of this snapshot.

## Clean-copy check

Run the script from this folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\verify.ps1
```

The script copies this folder to a new folder under `%TEMP%`, runs dumps,
`--interp`, `-g AetherC --build`, `-g AetherC --run`, and a build that uses
`include\libAether\v0.xpp`, checks the results, prints `ALL PASS`, and removes
the temporary copy. It needs `gcc` on `PATH` for the native build checks.

## Building Catpp from source (optional)

The snapshot keeps the source tree and the bash build scripts. From Git Bash:

```sh
bash build.sh
```

`build.sh` uses the stored `catpp.exe` in this folder as the bootstrap
compiler. `bash selfhost.sh` checks that stage 2 and stage 3 C output are
identical. `bash tests/demos.sh` runs the demos. See `tests/README.md`.
`catpp --help` lists all options.

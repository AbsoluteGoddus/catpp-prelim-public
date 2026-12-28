# Catpp

Catpp is the X++ compiler and interpreter for v0.

This folder is a public snapshot of the Catpp source tree named `ee60d1f`.
The snapshot test suite has 928 tests; all pass.
It holds ready-to-run headless Windows binaries for the compiler and the
language server: `catpp.exe` and `xpp-lsp.exe`.

## What is included

- `catpp.exe`: Windows x64 compiler console tool, built from this snapshot
  (Catpp commit `ee60d1f`). Size 2,060,800 bytes. SHA-256:
  `a05e7b9fb538118634dd776717a6d58d67e8716bf746f018f1dd707b7fe718b7`.
- `xpp-lsp.exe`: Windows x64 language server, built from this snapshot with
  `bash lsp/build.sh`. Size 2,591,459 bytes. SHA-256:
  `2bd89734a5ae323c002186c231150bb77b62bd88ffb466cc0f95e6196cb33cbe`.
- `include/`: C headers (`csupport.h`, `catpp_net_os.h`) and the X++ standard
  sources (`libAether/`, `apex/`). The compiler reads these files when a
  program includes them. They are not embedded in `catpp.exe`.
- `code/`, `analysis/`, `lsp/`, `demos/`, `tests/`, `spec/`, `stress/`,
  `bench/`: the source tree of the snapshot, with build and test scripts.
- `verify.ps1`: clean-copy check for this folder (see below).
- `LICENSE`, `.gitignore`, `.gitattributes`: licence and repository text rules.

## What is not included

- `.git/`, `.catpp/`, `build/`, and `lsp.zip`.
- A C compiler. Native builds need one; see below.
- The snapshot has no logs, editor configs, or absolute paths of the build
  machine. `catpp.exe` and `xpp-lsp.exe` have no debug information and no
  build-machine paths.

## Requirements

- 64-bit Windows for the shipped `catpp.exe` and `xpp-lsp.exe`.
- No extra install for dumps and `--interp`.
- For `-g AetherC --build`, `-g AetherC --run`, and the LSP build from source:
  `gcc` must be on `PATH`, or `CC` must be set to the C compiler path/command.
  The compiler calls `gcc` by default, or the value of `CC`. It runs
  `-std=c11` with `-O0` (or `-O1` with `--opt`) and links with `-lws2_32` on
  Windows and `-pthread` on Linux.
  Tested with GCC 16.2.0. On Windows, install MinGW-w64 GCC or MSYS2 UCRT64/MINGW64
  GCC and put `gcc.exe` on `PATH`, or set `CC`, for example in Git Bash:
  `export CC=/c/msys64/ucrt64/bin/gcc.exe`.

The C compiler is not shipped in this folder because MinGW GCC is large and
has its own licence terms. Install it separately.

## How to run

Run these commands from this folder (the snapshot root) in PowerShell, `cmd.exe`,
or Git Bash. All paths on the command line are relative to the current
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
module. Build files go to `.catpp/cache/` under the current directory. Set
`CATPP_CACHE_DIR` to use another folder. Use `--no-cache` or
`CATPP_NO_CACHE=1` to turn the cache off. Use `--emit-single` or
`CATPP_EMIT=single` to emit one C file.

- `CC`: C compiler command (default `gcc`).
- `--jobs <N>` or `CATPP_BUILD_JOBS`: limit parallel module compiles.
- `NUMBER_OF_PROCESSORS`: read for the default job count.
- `CATPP_BUILD_TIMING`: print build timing lines to stderr.

Generated C for quoted `@c_include` paths uses paths relative to the generated
C directory, so the output compiles when the project folder is moved or copied.

## Build the LSP from source

`bash lsp/build.sh` emits `build/lsp/main.c`, compiles it with `lsp/support.c`,
and writes `build/xpp-lsp.exe`. `lsp/build.sh` uses `CC` when set, otherwise
`gcc`; `gcc` must be on `PATH` or `CC` must point to it. It uses `build/catpp.exe`
when it exists, otherwise it runs `bash build.sh`. On Windows, set
`CATPP_BINARIES` to this folder when no sibling binary store exists.

### Windows (Git Bash)

```sh
export CATPP_BINARIES="$PWD"
export CC=gcc          # or full path, for example /c/msys64/ucrt64/bin/gcc.exe
bash lsp/build.sh
cp build/xpp-lsp.exe xpp-lsp.exe
```

The explicit form of the same build:

```sh
mkdir -p build/lsp
./build/catpp.exe lsp/src/main.xpp -g AetherC --emit-single -o build/lsp/main.c
"${CC:-gcc}" -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe build/lsp/main.c lsp/support.c -o build/xpp-lsp.exe
cp build/xpp-lsp.exe xpp-lsp.exe
```

### Linux

The shipped `catpp.exe` and `xpp-lsp.exe` are Windows x64 binaries. On Linux,
use a native Linux Catpp compiler built from this source, or set `CATPP` to its
path. Set `CC` to `gcc` on `PATH` or to the full path of the C compiler.

```sh
export CATPP="$PWD/build/catpp.exe"   # native Linux Catpp compiler
export CC=gcc                         # or full path to gcc
bash lsp/build.sh
cp build/xpp-lsp.exe xpp-lsp.exe
```

The explicit form of the same build:

```sh
mkdir -p build/lsp
./build/catpp.exe lsp/src/main.xpp -g AetherC --emit-single -o build/lsp/main.c
"${CC:-gcc}" -std=c11 -fno-asynchronous-unwind-tables -fno-stack-protector -fno-ident -pipe build/lsp/main.c lsp/support.c -o build/xpp-lsp.exe
cp build/xpp-lsp.exe xpp-lsp.exe
```

## Clean-copy check

Run the script from this folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\verify.ps1
```

The script copies this folder to a new folder under `%TEMP%`, runs dumps,
`--interp`, `-g AetherC --build`, `-g AetherC --run`, and a build that uses
`include\libAether\v0.xpp`, checks the results, prints `ALL PASS`, and removes
the temporary copy. It needs `gcc` on `PATH` for the native build checks.

A clean copy can also be checked from Git Bash:

```sh
rm -rf .catpp build
CATPP_BINARIES="$(cd .. && pwd)/catpp_binaries" bash build.sh --full
bash lsp/build.sh
./build/tester.exe ./build/catpp.exe tests
bash lsp/tests/run.sh
```

Set `CATPP_BINARIES` to the folder that contains the bootstrap `catpp.exe`.
Inside this snapshot, `CATPP_BINARIES="$PWD"` uses the shipped `catpp.exe`.

## Building Catpp from source (optional)

The snapshot keeps the source tree and the bash build scripts. From Git Bash:

```sh
bash build.sh
```

Set `CATPP_BINARIES` to the folder that holds the bootstrap `catpp.exe` (or to
`"$PWD"` to use the `catpp.exe` in this folder). `bash build.sh --full`
rebuilds Catpp by Catpp. `bash selfhost.sh` checks that stage 2 and stage 3 C
output are identical. `bash tests/demos.sh` runs the demos. See `tests/README.md`.
`catpp --help` lists all options.

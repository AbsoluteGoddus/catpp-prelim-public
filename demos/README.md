# Catpp demos

This folder holds the 20 required demo programs and their expected outputs.
The required demos are `demo`, `demo2` through `demo5`, and `demo7` through
`demo21`. `test_include.xpp` is the shared include file they use.

Run the demo check from the repository root:

```sh
tests/demos.sh
```

The script compiles each demo with Catpp (`check --emit c`), builds it with gcc,
runs it, and compares stdout and the exit code with `expected/<name>.stdout`
and `expected/<name>.exit`.

rXPP is no longer part of the build or tests. The demo sources and expected
outputs are stored in this repository.

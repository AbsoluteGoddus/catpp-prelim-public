# X++ Language Server

A headless X++ language server written in X++. It lives in `lsp/` and does not
touch the Python server, `rXPP`, or the compiler sources.

## Build and test

```sh
bash lsp/build.sh
bash lsp/tests/run.sh
```

`lsp/build.sh` uses the cached Catpp compiler (`build/catpp.exe`) and the
normal AetherC + gcc path. It writes `build/xpp-lsp.exe`. `lsp/` is outside the
`build.sh` globs, so the compiler build and its timing stay the same.

## Features

- JSON-RPC 2.0 over stdin/stdout with `Content-Length` framing.
- Lifecycle: `initialize`, `initialized`, `shutdown`, `exit`, and ignored
  `$/setTrace`.
- Diagnostics on `didOpen` and `didChange`; clear on `didClose`.
- Completion: keywords, indexed symbols, member completion after `.`, `->`,
  `::`, anonymous `c8[]` fields, function snippets, docs and readonly tags.
- Hover with Markdown docs, go to definition, find references.
- Document symbols and workspace symbol search.
- Signature help, semantic tokens full.
- Conservative formatting: trims trailing spaces and ensures a final newline.
- Workspace `.xpp` indexing, open-document cache, UTF-16 positions, CRLF.

## Front end reuse

The server includes the shared Catpp lexer, parser, AST, source manager and
diagnostics. Symbol spans and syntax diagnostics come from the real parser.
Type text and APEX are included through `typetext` and the parser's macro path.
The server does not run compiler processing, comptime evaluation, or generated
`@include` files.

Types, positions and names use `String::View` views. The server code also uses a
class for server state, a local overloaded `operator==`, a literal suffix
(`0u64`), comptime constants, templates (`Vec<T>`), and `@static_root` modules.

## Differences from the Python reference

- The Python server has no `textDocument/formatting` handler. Formatting is a
  new, conservative feature here.
- The Python server scans text with regexes and delimiter/semicolon heuristics.
  This server uses the Catpp lexer and parser spans and parser diagnostics.
- The Python server rescans the workspace per request. This server caches
  documents and updates open files on change.
- Compiler semantic checks are not reused in this first version: processing is
  tied to the CLI and interpreter.

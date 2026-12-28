# X++ HTML and networking libraries

Design notes, 2026-12-24. This is library design, not a description of what Cat++ implements.

**Rule for implementers:** build only what is under "Decided". Ask about anything under "Open" before building it.

## Decided

### `libAether::HTML`
- `libAether::HTML` is a small HTML builder. It appends escaped text, tags with attributes, and raw text, and returns an owned `libAether::TL::String`.
- `String` is the small owned byte string type in `include/libAether/TL/String.xpp` (included by `include/libAether/HTML.xpp`). It is not a general text library.
- Methods live on the types and are called with `operator.` style: `Builder.text`, `Builder.raw`, `Builder.open`, `Builder.close`, `Builder.open_attr`, `Builder.begin`, `Builder.attr`, `Builder.end_begin`, and `Builder.build`. There are no free C-style html functions.
- Escaping is correct by default. Text escapes `&`, `<`, `>`, `"`, and `'`. Attribute values use the same escaping. Tag and attribute names are trusted.
- `raw` is the explicit escape hatch. It appends bytes without escaping.
- The builder is crude and small. It has one growable byte buffer, no DOM, no parser, no templates, no minification, and no streaming.

### `libAether::Net`
- Blocking IPv4 TCP only. A listener binds `127.0.0.1` (port 0 picks a free port), accepts one connection at a time, and returns a connection. A connection connects to `127.0.0.1`, reads up to N bytes, and writes all bytes.
- Operations return `libAether::v0::alloc::Result<T, libAether::Net::Error>`. There are no exceptions and no hidden traps for expected I/O errors. `Listener.accept_one`, `Connection.read_up_to`, and `Connection.write_all` take explicit `timeout_ms` arguments and return `Error::TimedOut`. Methods are `Listener.start`, `Listener.accept_one`, `Connection.connect_loopback`, `Connection.read_up_to`, `Connection.write_all`, and `close`.
- No raw pointers in the public API. Socket handles, address structures, and byte buffers stay inside the module. Strings cross the boundary for read and write data.
- Sockets reach the OS only through `extern("C")` declarations of POSIX/Winsock functions: `socket`, `bind`, `listen`, `accept`, `connect`, `send`, `recv`, `shutdown`, and `getsockname`. `include/catpp_net_os.h` adds only small platform shims for startup/cleanup, close, and waiting with a timeout.
- Every error path closes any handle it opened and balances Winsock startup/cleanup. Callers close listeners and connections with `close`; close is safe to call twice. `String` has a manual `destroy` method.
- Platform split is compile-time: `_WIN32` selects Winsock, otherwise POSIX headers and close/startup shims. Catpp has no target-OS comptime query in this tree, so the split lives in the C header included by `@c_include`.

### Tiny HTTP server
- One server type in `libAether::Net` reads a request line and headers into a fixed 4096-byte buffer, dispatches to one handler `Response(Request)`, and writes one response. One handler, no middleware, no keep-alive.
- `Request` carries method, path, version, and raw headers text. `Response` carries status, content type, and body (`libAether::TL::String`). The handler returns a `Response`; the server writes and frees request and response strings.
- The response uses `HTTP/1.1`, `Content-Length`, `Content-Type`, `Connection: close`, and then closes the connection. Status reasons cover 200, 400, 404, and 500; other codes use `OK`.
- The end-to-end test uses a single-process, goroutine-free helper: it connects before the server calls accept, because the listening socket backlog completes the TCP handshake. No second process, thread, or interpreter path is needed.

### Demo
- `demos/html_net_demo.xpp` builds a page with `libAether::HTML`, prints the URL `http://127.0.0.1:<port>/`, retries idle accept timeouts until one request arrives, serves it, and exits. Run it with `catpp.exe demos/html_net_demo.xpp -g AetherC --run`.

### Out of scope
- Chunked encoding, keep-alive, TLS, IPv6, DNS, HTTP/2, URL parsing, query parsing, header maps, multiple handlers, middleware, async, and any chunk limit beyond the fixed 4096-byte request buffer.

### Platforms tested
- Tested on Windows (MSYS2 UCRT64 gcc). The POSIX branch in `include/catpp_net_os.h` is written for Linux but was not run here.

## Open
- Whether `String` should get automatic release (destructor or ownership type) instead of manual `destroy`.
- Whether `Request` needs header lookup instead of raw headers text.
- Whether timeouts should be configurable on the server type instead of fixed per operation.
- Linux runtime testing and a Catpp-level target-OS comptime value.

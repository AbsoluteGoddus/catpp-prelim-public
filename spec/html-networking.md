# X++ HTML and networking libraries

Design notes, 2026-12-24; updated 2026-12-29 for the parser, URL, headers, and HTTP client work.

This is library design, not a description of what Cat++ implements.

**Rule for implementers:** build only what is under "Decided". Ask about anything under "Open" before building it.

## Decided

### Names and layout
- The request words the modules in lowercase; the source and tests keep the existing uppercase module names `libAether::HTML` and `libAether::Net`.
- The HTML document tree/parser lives in `include/libAether/HTML/Parser.xpp`, included by `include/libAether/HTML.xpp`. The HTTP client helpers live in `include/libAether/Net/Http.xpp`, included by `include/libAether/Net.xpp`. The public module names are unchanged.

### `libAether::HTML`
- `libAether::HTML` has a small HTML builder and a crude document tree/parser/renderer. It appends escaped text, tags with attributes, and raw text, and returns an owned `libAether::TL::String`.
- `String` is the small owned byte string type in `include/libAether/TL/String.xpp` (included by `include/libAether/HTML.xpp`). It is not a general text library.
- Methods live on the types and are called with `operator.` style: `Builder.text`, `Builder.raw`, `Builder.open`, `Builder.close`, `Builder.open_attr`, `Builder.begin`, `Builder.attr`, `Builder.end_begin`, and `Builder.build`. There are no free C-style html functions.
- Escaping is correct by default. Text escapes `&`, `<`, `>`, `"`, and `'`. Attribute values use the same escaping. Tag and attribute names are trusted.
- `raw` is the explicit escape hatch. It appends bytes without escaping.
- **Document tree:** `Document.parse(c8*)` and `Document.parse_string(String&)` build an owned tree of `Node` values backed by an internal `Arena`; `destroy()` frees the tree and resets the arena. Index 0 is a synthetic empty root node; top-level nodes are its children. The tree stores text nodes (`is_text()`) and element nodes (`is_element()`), with `tag()`, `text()`, `attr_count()`, `attr_name(i)`, `attr_value(i)`, and `attr(name)`. Document walkers are `node_count`, `node_at`, `parent_of`, `next_sibling_of`, `child_count`, `child_at`, `find_first(element_tag)`, and `text_content(index)`.
- `node_at` returns a read-only value copy of a node; callers do not destroy it. `Document.destroy()` destroys all nodes and attributes.
- **Parser choices (simplest thing that works):** parses tags, quoted/unquoted attributes, text, void tags, and self-closing tags; skips comments, doctype, and processing instructions; ignores mismatched closing tags; decodes `&amp;`, `&lt;`, `&gt;`, `&quot;`, `&#39;`, and `&apos;` to their characters. Unknown entities stay literal. Malformed markup (unterminated tag/comment/quote, missing attribute value delimiter, empty tag name) returns false and leaves an empty tree. There is no validation, implied tags, or error recovery beyond that.
- **Renderer:** `Document.render()` returns a new owned `String`; `render(String& out)` writes into an owned output string. It walks the tree through `Builder`, so text and attributes are escaped again. Output is normalized: attributes are double-quoted, void and self-closed elements render as `<tag/>`, and comments/doctype are dropped. A parse/render/parse/render round trip is stable on supported input.
- The builder and parser are crude and small. It has one growable byte buffer for the builder, an arena-backed node/attribute array, no full HTML compliance, no CSS/JS, no templates, no minification, and no streaming.

### `libAether::Net`
- Blocking IPv4 TCP only. A listener binds `127.0.0.1` (port 0 picks a free port), accepts one connection at a time, and returns a connection. A connection connects to `127.0.0.1`, reads up to N bytes, and writes all bytes.
- Operations return `libAether::TL::Result<T, libAether::Net::Error>`. There are no exceptions and no hidden traps for expected I/O errors. `Listener.accept_one`, `Connection.read_up_to`, and `Connection.write_all` take explicit `timeout_ms` arguments and return `Error::TimedOut`. Methods are `Listener.start`, `Listener.accept_one`, `Connection.connect_loopback`, `Connection.read_up_to`, `Connection.write_all`, and `close`.
- No raw pointers in the public API. Socket handles, address structures, and byte buffers stay inside the module. Strings cross the boundary for read and write data.
- Sockets reach the OS only through `extern("C")` declarations of POSIX/Winsock functions: `socket`, `bind`, `listen`, `accept`, `connect`, `send`, `recv`, `shutdown`, and `getsockname`. `include/catpp_net_os.h` adds only small platform shims for startup/cleanup, close, and waiting with a timeout.
- Every error path closes any handle it opened and balances Winsock startup/cleanup. Callers close listeners and connections with `close`; close is safe to call twice. `String` has a manual `destroy` method.
- Platform split is compile-time: `_WIN32` selects Winsock, otherwise POSIX headers and close/startup shims. Catpp has no target-OS comptime query in this tree, so the split lives in the C header included by `@c_include`.
- Errors add `BadUrl` and `BadResponse` for URL, request-header, and HTTP response failures.

### URL and headers
- `Url.parse(c8*)` parses only lowercase `http://` URLs. It exposes `host`, `port` (default 80), `path` (default `/`), and `query` (empty when absent), and `destroy()`. It rejects empty hosts, ports outside 1..65535, non-digit ports, missing `://`, other schemes, and embedded spaces/control bytes. It does not percent-decode or validate host syntax beyond that; host lookup/dialing is the client's job.
- `Headers` stores a raw `Name: value\r\n` block. `parse(c8*)` and `parse_range(String&, start, stop)` reject lines without a colon or with an empty name, and stop at a blank line. `count`, `name_at`, `value_at`, and case-insensitive `get(name)` look up parsed lines; names have trailing spaces stripped and values have surrounding spaces/tabs stripped. `destroy()` frees the raw block.
- `Response` gains `headers` (a `Headers`) alongside `status`, `content_type`, and `body`; `Response.destroy()` destroys all owned strings, including headers.

### HTTP/1.1 client
- `HttpClient` builds requests with `build_get_request(url, extra_headers)` and `build_post_request(url, content_type, body, extra_headers)`. Extra headers are raw `Name: value\r\n` lines; missing final CRLF is added. Requests send `HTTP/1.1`, a `Host` header (with `:port` when not 80), explicit headers, `Connection: close`, and for POST `Content-Type` (default `application/octet-stream`) and `Content-Length`, then the body. Request builders return owned `String` values and `Error::BadUrl` for bad URLs.
- `parse_response(String& raw, Response& out)` parses the status line (`HTTP/1.x`), headers, and body. Status must be 100..599. It copies `Content-Length` bytes when present (rejecting a short body) and otherwise copies the remaining bytes; extra bytes after a declared body are ignored. It returns `Result<bool, Error>` with `Error::BadResponse` on malformed input.
- `get_on(Connection&, url, extra_headers, timeout_ms)` and `post_on(Connection&, url, content_type, body, extra_headers, timeout_ms)` write one request on an already open connection and read one response. They read through the socket with the supplied timeout: headers are capped at 64 KiB, bodies at 4 MiB, and a response without `Content-Length` is read until the peer closes. `get(...)` and `post(...)` parse the URL, allow only loopback hosts `127.0.0.1`/`localhost` (other hosts return `Error::BadUrl`), connect with `Connection.connect_loopback`, run the corresponding `_on` call, and close the socket. Every socket wait uses the explicit timeout; there is no hidden blocking wait.
- The client is deliberately small: one request/response per connection, no keep-alive, redirects, cookies, compression, authentication, or chunked transfer decoding.

### Tiny HTTP server
- One server type in `libAether::Net` reads a request line and headers into a fixed 4096-byte buffer, dispatches to one handler `Response(Request)`, and writes one response. One handler, no middleware, no keep-alive.
- `Request` carries method, path, version, and raw headers text. `Response` carries status, content type, headers, and body (`libAether::TL::String`). The handler returns a `Response`; the server writes and frees request and response strings. The server does not emit the optional `Response.headers` block; they are for client responses.
- The response uses `HTTP/1.1`, `Content-Length`, `Content-Type`, `Connection: close`, and then closes the connection. Status reasons cover 200, 400, 404, and 500; other codes use `OK`.
- The end-to-end test uses a single-process, goroutine-free helper: it connects before the server calls accept, because the listening socket backlog completes the TCP handshake. No second process, thread, or interpreter path is needed. For client tests, the accepted side queues the response before the client writes its request and reads, so one thread cannot deadlock.

### Demo and showcase
- `demos/html_net_demo.xpp` builds a page with `libAether::HTML`, prints the URL `http://127.0.0.1:<port>/`, retries idle accept timeouts until one request arrives, serves it, and exits. Run it with `catpp.exe run --backend c demos/html_net_demo.xpp`.
- The requested showcase lives at `projects/html-net/` (instead of the standing `examples/<feature>/` convention). `projects/html-net/serve_page.xpp` serves one fixed page over TCP on a given port (default 8080) and exits after one request. `projects/html-net/fetch_page.xpp` fetches a loopback URL (first argument, default `http://127.0.0.1:8080/`), parses it with `libAether::HTML`, and prints the title and every `<a href>`. `projects/html-net/README.md` has the two-terminal run commands.

### Out of scope
- Chunked encoding, keep-alive, TLS, IPv6, DNS, HTTP/2, redirects, cookies, compression, authentication, percent-decoding, query parsing, mutable header maps, multiple handlers, middleware, async, full HTML compliance, and any chunk limit beyond the stated fixed bounds (4096-byte request buffer, 64 KiB client headers, 4 MiB client body).

### Platforms tested
- Tested on Windows (MSYS2 UCRT64 gcc). The POSIX branch in `include/catpp_net_os.h` is written for Linux but was not run here.

## Open
- Whether `String` should get automatic release (destructor or ownership type) instead of manual `destroy`.
- Whether `Request` needs header lookup instead of raw headers text.
- Whether timeouts should be configurable on the server type instead of fixed per operation.
- Linux runtime testing and a Catpp-level target-OS comptime value.

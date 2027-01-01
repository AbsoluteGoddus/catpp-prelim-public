# X++ LSP improvements

Notes for the X++ language server under `lsp/` (built on `catpp::Workspace` in `code/v0/api/workspace.xpp`), 2026-12-23.

The server works in RustRover and CLion through LSP4IJ. It is faster than the Python server and does not fail on large files. This document lists what is still weak in the editor, compared with the IDE's own C++ support, and what else can be added.

Rules carried over: API and LSP work only; commit after each turn; never push; commit only files you change; `lsp/src/*.xpp` under 571 lines (Python parity limit); gates after each pass: LSP build, `bash lsp/tests/run.sh`, 377 compiler tests, 20/20 demos, `bash selfhost.sh` with stage 2 and 3 C identical.

## Implementation status (2026-12-24)

Done in the main Catpp tree and the binary store:

- Hover: fenced `cpp` signature block (LSP4IJ colors it with the IDE C++ lexer/TextMate), kind line, enclosing-type/namespace context, deprecation marker, type/value section, member list for types, Doxygen `/** ... */` and `///` docs rendered as Markdown with `@param`, `@return`, `@see` symbol links, paragraphs and lists, plus a hover range on the word under the cursor.
- Document symbols: hierarchical `DocumentSymbol[]` (module/namespace -> class/struct/enum -> field/method/parameter, top-level functions/globals at the root) with full declaration `range` and name `selectionRange`. LSP4IJ builds breadcrumbs and sticky lines from this response; sticky lines need JetBrains 2024.1+ and are on by default for LSP4IJ language definitions. The server does not require a special client capability; it always returns the hierarchical form. Ensure sticky lines are enabled in the IDE if the setting is off.
- Semantic tokens: legend includes namespace, type, class, struct, enum, enumMember, typeParameter, template, trait, function, method, property, field, parameter, variable, operator, attribute, macro, builtinType, this, keyword, string, number, comment and decorator; modifiers include declaration, definition, readonly, static, deprecated, defaultLibrary, comptime, modification and documentation. Resolution is scope-aware (locals and parameters beat globals, members resolve through the receiver type, same-document and open workspace docs resolve cross-file), and multi-line constructs and doc blocks emit stable line-split tokens. `augmentsSyntaxTokens` is respected by returning the full token stream so the IDE can layer it over its own highlighting.
- Inlay hints: parameter names at calls plus an inferred return type hint on `let name = function(...)`.

Exact client-side requirement: copy the rebuilt `build/xpp-lsp.exe` over `xpp-lsp.exe` (the store README is updated with commit, message, size and SHA-256), then in RustRover/LSP4IJ **restart the X++ language server** so the running process loads the new binary. No other editor setting is required for hover or semantic highlighting; sticky lines use the existing LSP4IJ breadcrumbs/sticky-lines feature.

## 1. Doc comments and markdown

- Doc comments keep full markdown as content, in multi-line doxygen style:

```xpp
/**
# Test
## Test2
*/
```

- Do not use Rust style (`///`, `//!`) for docs.
- The server must read doxygen block comments and render the markdown body in hover, completion docs and signature help. Headings, bold, inline code, fenced blocks, lists and paragraphs all render.
- Strip the leading `*` decoration of doxygen comments before rendering.

## 2. Hover

What CLion shows and the current server does not:

- A kind line: `private method`, `public method`, `function`, `local variable`, `struct`, `field`, `enum`, and so on.
- A wrapped, syntax-colored signature, including `static`, `inline`, `const`, return type, name, template/type parameters and parameters. Put it in a markdown fenced code block with a language tag. LSP4IJ colors fenced code by matching the tag to a file extension, so pick a tag the IDE can color.
- A context line: `in class CLI`, `in namespace fmt::inline v11`.
- For structs and classes: size, alignment and wasted padding (from the compiler's layout rules), plus the fields.
- Docs below the signature: markdown, and doxygen tags (`@param`, `@return`, `@see`, `@deprecated`) formatted.
- Links in hover markdown:
  - external URLs (`[text](https://...)`) for websites in docs;
  - symbol links (`[other](file:///abs/path.xpp#L<line>:<column>)`) which LSP4IJ opens at that line and column, so clicking a symbol in the docs jumps to its declaration;
  - `@see Syl` and similar tags become such symbol links;
  - reStructuredText or doxygen references to symbols in the body (`{@link Syl}`) become links too.
- Deprecated symbols marked as deprecated.

Current hover output for comparison (flat):

```
i32 run_one(c8* exe, c8* tests_dir, c8* name)

tester::run_one

Test Test2
```

Limit from the client: LSP4IJ `file://` links open the file at the line; it does not show the linked symbol's docs in the popup, and does not open custom link schemes.

## 3. Document symbols and the breadcrumb bar

- RustRover shows a bar at the top with the current path (namespace, class, section, method), and sticky lines. LSP4IJ builds breadcrumbs and sticky lines from `textDocument/documentSymbol`.
- Today the server returns a flat list of symbols with `containerName`. Return hierarchical `DocumentSymbol` instead, with children and proper ranges:
  - namespaces and modules, then classes, structs, enums, enum structs;
  - inside them fields, constants, constructors, methods, operators, and `public` block traits if useful (old `public:`/`private:` sections are accepted input);
  - top-level functions and globals;
  - `full` document range and `selectionRange` for each.
- Check the Structure view too, it uses the same response.

## 4. Semantic highlighting

- LSP4IJ announces `augmentsSyntaxTokens`, so keywords, strings and comments are colored by the IDE. There is no X++ grammar in the IDE, so every token the server does not classify stays plain white. Today's screenshot is mostly white with a few blue tokens.
- The current `semantic_tokens_json` matches each identifier to the first symbol with that name in the same file, then guesses `function` if `(` follows. That is why locals, parameters, fields and methods look alike or look wrong.
- Replace it with resolution-based tokens:
  - token types: namespace, type, class, struct, enum, enum member, type parameter, function and method (declaration and call separately), property, field, parameter, variable (local), operator, attribute/macro, builtin type, `this`;
  - modifiers: declaration, definition, readonly, static, deprecated, defaultLibrary, modification, documentation;
  - scope-aware: a local or parameter with the same name as a global must get the local's type; members resolve through the receiver's type; cross-file symbols resolve through the workspace;
  - operators can get the operator type so the IDE colors them like the C++ view.
- Extend the legend to whatever types are useful. LSP4IJ maps token types and modifiers to the IDE's colors, and supports custom types the server declares, deprecated strikethrough and default-library colors.

## 5. Completion

Current behaviour: keywords by prefix, plus every symbol of every open document by prefix, plus members after `.`, `::` and `->` resolved to the receiver type (including through comptime type aliases such as `PtrT` used without `()`, and members inside `public`, `required`, `defined` and `provided` block traits). Block-trait keywords `public`, `required`, `defined` and `provided` are offered without colons only where a declaration body fits (after `{`, `}` or `;`), not inside expressions or argument lists. Kind and detail on items, docs from resolve. The formatter rewrites old colon labels (`public:`, `require:`, `provide:`, `define:`) to the block-trait form (`public { ... };`, `required { ... };`, `provided { ... };`, `defined { ... };`).

What can be added, in rough priority order:

1. Scope-aware candidates: locals and parameters in scope first (most recent first), then members of the enclosing class/struct, then module symbols, then other workspace files. Filter by what is legal at the cursor, not just prefix.
2. Member completion through the real type: resolve `expr.`, `expr->`, `Name::`, `this.` to a type and list its fields, methods and extensions. Include extension methods from `extend`/`extension` blocks.
3. Kind and icon fidelity: method vs function vs field vs property vs variable vs enum member vs type vs namespace vs keyword. LSP completion kinds drive the icon.
4. Detail and docs: full signature as detail, markdown docs from doxygen comments on the item or on resolve.
5. Insert text: argument placeholder snippets (`name(${1:arg})`), insert vs replace ranges, `filterText`, `sortText` so scope order beats alphabetical.
6. Type-position completion: structs, classes, enums, type parameters and qualified names, with generic type arguments.
7. Context-specific items: field names in designated initializers (`{ .data = ... }`), enum values after `case` and in comparisons, names after `using`, labels after `goto`, attributes after `@` and `@c_include`, block traits `public`/`required`/`defined`/`provided` and keywords such as `safe` only where they fit.
8. Overloads: either one item per overload or a merged item; make sure `signatureHelp` and completion agree.
9. Trigger characters: `.`, `:`, `>`, `(`, `@`, `<`, space after a keyword is optional.

## 6. Other things that can be done

- Signature help from the same resolver: active overload, active parameter, parameter docs, `...` for variadics, `const` and default arguments.
- Inlay hints already show parameter names; add return type hints for `let` and type hints for literal arguments, and color them via the client.
- Code actions: "go to documentation", insert missing doc comment template, quick fixes with `file://` links to docs, "convert `///` to doxygen comment" if old Rust-style comments exist.
- Document links: make `@c_include`, `@static_include` and URLs in comments clickable.
- Structure view section headers (`public`, `required`, `defined`, `provided`; legacy colon labels are rewritten) and folding ranges aligned with it.
- Diagnostic messages with markdown and links to the relevant spec page, where LSP4IJ supports markdown diagnostics.
- CodeLens can be revisited later if the LSP4IJ click bug is fixed.
- Call hierarchy already exists; check it uses real resolution rather than name matching.
- Rename and references: check they refuse unsafe renames (for example a local vs a global with the same name) and work across files.

## 7. What the client (LSP4IJ) gives us

- Hover: syntax-colored markdown fenced code blocks, `file://` links open at `#L<line>:<column>`, external URLs. It does not show another symbol's docs inside the popup.
- Semantic tokens: `full` request; `augmentsSyntaxTokens` tells the server the IDE already colors keywords, strings and comments; custom token types and modifiers work; deprecated tokens are struck through.
- Breadcrumbs and sticky lines: from `textDocument/documentSymbol`.
- Structure view: from the same response.
- Formatting, inlay hints, code actions with resolve, diagnostic pull, workspace folders, file operations, cancellation.

## Out of scope

- DAP: not part of the LSP; keep it a separate application on top of the API.
- Features LSP4IJ does not support or that do not apply: moniker, inline value, document color, inline completion, linked editing, type hierarchy (X++ has extensions, not inheritance).

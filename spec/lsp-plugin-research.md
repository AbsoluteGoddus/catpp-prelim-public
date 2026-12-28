# LSP sticky lines and IntelliJ plugin route research

Date: 2026-12-24
Scope: research only. No Catpp product code, LSP server code or store binary changed.

## 1. Summary

- The X++ language server already advertises `documentSymbolProvider: true`, `semanticTokensProvider` (full + range), and returns valid hierarchical `DocumentSymbol[]` values with `range`, `selectionRange`, `kind`, `detail` and `children`.
- LSP4IJ does not use `foldingRange` or a custom request for sticky lines. It uses `textDocument/documentSymbol` through its `LSPBreadcrumbsProvider` (`breadcrumbsInfoProvider` extension point).
- In LSP4IJ 0.31.0, sticky lines are gated by `documentSymbolProvider` and enabled by default. Breadcrumbs settings are also enabled by default on this machine, and no competing breadcrumb provider handles plain text.
- The concrete 0.31.0 failure is in the plain-text/TextMate path: RustRover's sticky-lines collector asks for the PSI element at the **line end offset**. LSP4IJ's semantic-token view provider only returns a fake token PSI element when a semantic token covers that offset. At most line ends no token covers the exclusive end offset, so lookup falls back to the plain-text `PsiFile`. `LSPBreadcrumbsProvider.acceptStickyElement` only accepts `DocumentSymbolData`; the platform also stops climbing at a `PsiFile`. No `DocumentSymbolData` is ever returned, so no sticky line is produced.
- **No server-side change can fix this.** The document-symbol response is already what LSP4IJ consumes. The fix belongs in LSP4IJ's plain-text view-provider/breadcrumb layer, or in replacing LSP4IJ with a native plugin using `com.intellij.platform.lsp` and its `LspFileBreadcrumbsCollector`.
- Recommended route: build a thin JetBrains plugin using the platform LSP client API (`LspIntegrationProvider` + `ProjectWideLspClientDescriptor`) for `*.xpp`, launching `xpp-lsp.exe` over stdio. This gives document symbols, breadcrumbs, sticky lines, structure view, hover, semantic tokens and diagnostics without writing a PSI grammar. A full custom-language plugin is a much larger, separate step for indexing/PSI/refactoring.
- No plugin code was written in this task. The recommended first milestone is a minimal RustRover-native LSP plugin tested against the existing server.

## 2. Local setup and evidence

### Versions

| Item | Observed value |
|---|---|
| RustRover | `2026.3.3`, build `RR-263.9005.96` |
| RustRover install | `C:\Users\absol\AppData\Local\Programs\RustRover` |
| LSP4IJ | `0.31.0` |
| LSP4IJ jar | `%APPDATA%\JetBrains\RustRover2026.3\plugins\lsp4ij\lib\lsp4ij-0.31.0.jar` |
| LSP4IJ manifest | `Version: 0.31.0`, platform `2025.3`; plugin.xml `since-build="253"` |
| Server command | `E:\Dev\catpp_binaries\xpp-lsp.exe` |
| Server binary hash | `7b7333baa33c12e66d0a620e656a0a4223030bb94fa2dd4848e3353b0df11448` (same as `build/xpp-lsp.exe`) |

### LSP4IJ server definition

`%APPDATA%\JetBrains\RustRover2026.3\options\UserDefinedLanguageServerSettings.xml` defines server id `74977e21-7700-4e0e-b34b-e68abd71130e`:

- name `X++`
- command `E:\Dev\catpp_binaries\xpp-lsp.exe`
- mapping `*.xpp` -> languageId `xpp`
- no `clientConfiguration` override

`E:\Dev\Catpp-try\.idea\LanguageServersSettings.xml` maps the same server id and sets `serverTrace=verbose`; it does not override breadcrumbs or other client features. There are no persisted breadcrumbs/sticky-line overrides in the RustRover config; the runtime defaults in `EditorSettingsExternalizable$OptionSet` are `SHOW_BREADCRUMBS=true` and `SHOW_STICKY_LINES=true` with sticky limit 5.

### IDE log

`%LOCALAPPDATA%\JetBrains\RustRover2026.3\log\idea.log` contains no `documentSymbol`, breadcrumb or sticky-line errors. LSP4IJ entries are around `14:03`, `14:32`, `15:39` and `15:45`; the later warnings are unrelated or project-disposal warnings, not sticky-line failures. The log ends around `16:26`.

### Server capabilities and symbols

From `lsp/src/server.xpp` initialize response:

- `documentSymbolProvider: true`
- `semanticTokensProvider` with `full: true`, `range: true`
- `hoverProvider: true`, `definitionProvider: true`, `foldingRangeProvider: true`
- serverInfo `X++ Language Server 0.7.0`

A manual `textDocument/documentSymbol` test against `lsp/tests/fixtures/fixture.xpp` returns hierarchical symbols, for example:

- `Box`, kind 5, lines 3-6, children `value` (kind 8) and `get` (kind 6)
- `main`, kind 12, lines 11-15, children `b` and `x` (kind 13)

Each symbol has `name`, `kind`, `detail`, `range`, `selectionRange` and `children`. This satisfies LSP4IJ's symbol shape requirements.

## 3. How LSP4IJ 0.31.0 builds sticky lines

Reference clone: `E:\Dev\lsp4ij-ref`, tag `0.31.0` at commit `54ef6fc` (main also inspected at `efe3405`).

### LSP feature and registration

- Feature: `textDocument/documentSymbol` only. Not folding ranges, not a custom request.
- `LSPBreadcrumbsFeature` extends `AbstractLSPDocumentFeature`; its Javadoc says it is built on `LSPDocumentSymbolFeature`.
- `plugin.xml` registers:
  - `structureViewBuilder` (`LSPStructureViewBuilderProvider`)
  - `lang.psiStructureViewFactory` for `textmate` and plain text via `LSPDocumentSymbolStructureViewFactory`
  - `<breadcrumbsInfoProvider id="LSPBreadcrumbsProvider" implementation="...LSPBreadcrumbsProvider" order="last"/>`
- `LSPBreadcrumbsRefreshListener` is a project activity/lifecycle listener that refreshes open editors after the server reaches `started`; it exists because sticky lines can be queried before the server is ready.

### Capability and settings gates

- `LSPBreadcrumbsFeature.isSupported(file)` requires the document-symbol feature to be supported, which requires server capability `documentSymbolProvider`.
- `LSPBreadcrumbsFeature.isEnabled(file)` is `isExistingBreadcrumbsProviderOverrideable(file) || !hasThirdPartyBreadcrumbsProvider(file)`.
  - For user-defined servers, `UserDefinedBreadcrumbsFeature.isEnabled` defaults to enabled unless client configuration explicitly sets `breadcrumbs.enabled` false.
  - `isExistingBreadcrumbsProviderOverrideable` defaults to false; LSP4IJ only disables itself if another `BreadcrumbsProvider` matches a language in the file.
- `LSPBreadcrumbsProvider.getLanguages()` returns `LanguageServersRegistry.getSupportedLanguages()`. That registry scans mappings but also unconditionally adds `SimpleLanguageUtils.getSupportedSimpleLanguages()` (`TEXT` and TextMate fallbacks). Therefore the provider does list plain text and is selected for `.xpp`.
- On this machine no other installed `BreadcrumbsProvider` matches plain text or TextMate. Thus LSP4IJ's own provider is not disabled by provider conflict.
- RustRover's platform sticky-lines path also checks the global and per-language breadcrumbs settings through `BreadcrumbsUtilEx.findProvider(..., true)`. Both default to enabled here and no persisted override was found. This is a gate to keep in mind, but it is not the observed blocker.

### Symbol shape expectations

- Hierarchical `DocumentSymbol[]` is accepted (LSP4IJ converts flat `SymbolInformation[]` too).
- `range` is used to find the symbol containing a line/offset and to build parent/child nesting.
- `selectionRange` is used for navigation and caret/text offset.
- `name`, `kind`, `detail`, `children` are used for labels, icons and hierarchy.
- The server's current output is valid for this model.

### Why the closest containing symbol is needed

`LSPDocumentSymbolUtils.getDocumentSymbolData(element)`:

1. If the file view provider is an enabled `LSPSemanticTokensFileViewProvider`, it asks that provider for an effective offset. Otherwise it uses `element.getTextOffset()`.
2. It builds an `LSPDocumentSymbolStructureViewModel` for the file and walks the symbol tree breadth-first, keeping symbols whose `range` contains the offset.
3. It returns the deepest (last) containing `DocumentSymbolData`.

`LSPBreadcrumbsProvider` then:

- `acceptElement` returns true only for `DocumentSymbolData`.
- `getParent(element)`: calls `isSupported`; returns the file's parent for `PsiFile`, the symbol's parent for `DocumentSymbolData`, otherwise tries `getDocumentSymbolData(element)`.
- `getChildren(PsiFile)` returns top-level symbols; `getChildren(DocumentSymbolData)` returns child symbols.
- It does not override `acceptStickyElement`; the default calls `acceptElement`.

## 4. Why sticky lines fail for X++ today

This is the source-confirmed failure chain in the installed RustRover 2026.3.3 + LSP4IJ 0.31.0 combination. The running editor UI was not driven from this terminal, so the endpoint is derived from bytecode/source rather than a live debugger breakpoint.

1. RustRover computes sticky lines in `StickyLinesCollector.collectLines`. For every document line it calls `FileBreadcrumbsCollector.computeStickyLineInfos(vFile, document, lineEndOffset)` using `document.getLineEndOffset(line)`.
2. `FileBreadcrumbsCollector.findBreadcrumbsCollector` picks the first collector whose `handlesFile(vFile)` is true. For `.xpp`, `PsiFileBreadcrumbsCollector.handlesFile` is true because `BreadcrumbsUtilEx.findProvider` returns LSP4IJ's provider.
3. `PsiFileBreadcrumbsCollector.computeStickyLineInfos` calls `findStartElement` -> `findFirstBreadcrumbedElement(lineEndOffset, ..., acceptSticky=true)`. That method calls `FileViewProvider.findElementAt(lineEndOffset, language)` for the file's languages.
4. LSP4IJ installs `LSPSemanticTokensStructurelessFileViewProvider` for plain-text file types associated with a language server. Its `findElementAt(offset, language)` first calls `getSemanticTokenElement(offset)`.
   - If semantic tokens exist for the file, `getSemanticToken(offset)` returns a token only when `offset < token.getTextRange().getEndOffset()`.
   - The line-end offset is an exclusive end offset, immediately after the last token on the line (or on a blank line). Normally no semantic token covers it. The lookup returns null and the provider falls back to the inherited plain-text view provider.
   - Plain text has no PSI tree below the file, so the element at that offset is the `PsiFile` itself.
5. `findFirstBreadcrumbedElement` asks `findProviderForElement(PsiFile, ...)` and calls `acceptStickyElement(PsiFile)`. LSP4IJ accepts only `DocumentSymbolData`, so this returns false.
6. The platform checks `if (element instanceof PsiFile) goto 192` and does **not** call the provider's `getParent` for a `PsiFile`. Even if it did, `LSPBreadcrumbsProvider.getParent(PsiFile)` returns the directory, not the closest document symbol. The search ends with no symbol, so the line yields no sticky line.
7. Result: sticky lines stay absent for the whole `.xpp` file, including lines inside `Box`, `main` and their children, even though `textDocument/documentSymbol` returns the hierarchy and hover/semantic highlighting work.

### Why the existing tests do not catch it

LSP4IJ 0.31.0 has only `TypeScriptBreadcrumbsProviderTest` for breadcrumbs (`*.ts`, a real PSI language). It has no plain-text/TextMate sticky-lines test. The structureless semantic-token view provider is exercised by semantic-token tests, not by the breadcrumb provider test. There is no sticky-line fix after 0.31.0 in the inspected breadcrumb files; main vs 0.31.0 only changes an experimental annotation, a newline, and structure-view location text.

### Exact fix

There is no minimal X++ LSP server change that fixes this:

- `documentSymbolProvider: true` is already advertised.
- `DocumentSymbol[]` hierarchy, kinds, `range` and `selectionRange` are already present and valid.
- Switching to flat `SymbolInformation[]`, changing kinds, or changing `foldingRange` does not bypass the plain-text PSI dead end.
- The failure occurs before the symbol tree can be used, while mapping a line-end offset to a start element.

The real fix is client-side, in one of these forms:

1. **Preferred product route: native IntelliJ LSP plugin.** Use `com.intellij.platform.lsp`; its `LspFileBreadcrumbsCollector` calls document symbols directly and does not rely on plain-text PSI or the legacy `breadcrumbsInfoProvider` path. This is the recommended first milestone below.
2. **Upstream LSP4IJ fix.** In LSP4IJ, make the structureless plain-text path provide a symbol-aware start element for offsets not covered by a semantic token (or replace/augment the legacy breadcrumb provider with a `FileBreadcrumbsCollector` similar to the platform LSP client). An upstream issue should include the line-end-offset analysis, a `.xpp`/plain-text reproduction and a regression test for a structureless file. This is outside Catpp scope and depends on LSP4IJ accepting and releasing a fix.
3. **Diagnostic workaround only (unverified).** Disabling semantic tokens for the X++ server before opening the file may make LSP4IJ fall back to a file-level semantic-token element carrying the requested offset, which can reach `DocumentSymbolData`. This would sacrifice the improved semantic highlighting and was not tested in the running IDE. It is not a recommended solution.

## 5. IntelliJ Platform plugin route

### Plugin project structure

- Modern plugin build uses the IntelliJ Platform Gradle Plugin 2.x (`org.jetbrains.intellij.platform`; current release line around `2.20.x` as of late 2026), Gradle 9+, and Kotlin/Java source under `src/main/kotlin` or `src/main/java` with `src/main/resources/META-INF/plugin.xml`.
- A local RustRover target can be referenced with `intellijPlatform { local(...) }` or `rustRover("2026.3.3")`; CLion can be added as a second target/verification target.
- `sinceBuild`/`untilBuild` control IDE compatibility. For this feature, `sinceBuild = "253"` (2025.3, when platform LSP breadcrumbs/sticky lines became available) is the realistic minimum; `263` restricts to the 2026.3 line.
- Minimal plugin metadata depends on `com.intellij.modules.platform`; the LSP part should declare `com.intellij.modules.lsp` (optionally via a separate `lsp.xml` config file so the plugin still loads in IDEs without the LSP module).

### Built-in LSP client API

The installed RustRover 2026.3.3 contains both the newer and deprecated API names in `intellij.platform.lsp.jar` / `intellij.platform.lsp.impl.jar`:

- New API present: `com.intellij.platform.lsp.api.LspIntegrationProvider`, `LspClientDescriptor`, `ProjectWideLspClientDescriptor`, `LspClientManager`.
- Older deprecated names still present: `LspServerSupportProvider`, `LspServerDescriptor`, `ProjectWideLspServerDescriptor`, `LspServerManager`.
- Extension points exposed by the installed platform:
  - `com.intellij.platform.lsp.integrationProvider` with interface `com.intellij.platform.lsp.api.LspIntegrationProvider`
  - deprecated `com.intellij.platform.lsp.serverSupportProvider` with interface `com.intellij.platform.lsp.api.LspServerSupportProvider`

A thin plugin implementation is conceptually:

- `LspIntegrationProvider.fileOpened(project, file, starter)` checks `file.extension == "xpp"` and calls `starter.ensureClientStarted(descriptor)`.
- `ProjectWideLspClientDescriptor(project, "X++")` overrides `isSupportedFile(file)` for `*.xpp`, `createCommandLine()` to launch `xpp-lsp.exe` with stdio, and (if needed) `getLanguageId(file)` to return `xpp`.
- The platform handles initialization, process lifecycle, document sync, diagnostics, hover, semantic tokens, structure view and sticky lines. `startServerProcess()`/`createCommandLine()` replaces the need to hand-roll JSON-RPC.

Relevant platform behavior, confirmed from the installed jars and upstream source:

- `LspFileBreadcrumbsCollector.handlesFile(file)` is true when a built-in LSP client exists for the file; it calls `getDocumentSymbolsCaching(file)` and builds crumbs/sticky line infos directly from LSP `DocumentSymbol`.
- The collector's `requiresProvider()` is false, so the legacy `breadcrumbsInfoProvider` first-provider path and plain-text PSI limitation are bypassed.
- Platform LSP documentSymbol support powers File Structure, Breadcrumbs and Sticky Lines since 2025.3; semantic tokens since 2024.2. `LspCustomization`/`LspDocumentSymbolCustomizer` can toggle structure view and breadcrumbs (`breadcrumbsSupport` also controls sticky lines, diff headers, Recent Locations and navigation bar).
- Known compatibility caveat: the LSP API is public and documented but still evolving. 2026.1.4 renamed types (`LspServerSupportProvider` -> `LspIntegrationProvider`, etc.); `project.service<LspServerManager>()` returning null was also reported in 2026.1.4, with `LspClientManager.getInstance(project)` as the replacement. The installed 2026.3.3 has the new names. Pin/verify the API against the target IDE version.

### What a thin LSP plugin gives the user

Without any custom language or PSI parser:

- hover, diagnostics, completion, definition/references and other features the platform LSP client wires from the server capabilities
- semantic highlighting (the X++ server advertises full/range semantic tokens)
- File Structure from `textDocument/documentSymbol`
- breadcrumbs and **sticky lines** from `documentSymbol`
- workspace symbols, folding, inlay hints and other platform-supported LSP features where the server advertises them

### Full custom language plugin (PSI route)

Required pieces if Catpp wants native language support beyond LSP:

- `Language` subclass and `LanguageFileType` for `.xpp`, registered through `com.intellij.fileType`.
- Syntax highlighting via `SyntaxHighlighter`/`SyntaxHighlighterFactory` (lexer-based) or TextMate grammar, plus `Annotator` for local errors/semantic annotations if not using LSP tokens.
- `ParserDefinition` producing a PSI tree; declaration PSI elements for symbols; optional `IStubElementType`/stub indexes for indexing and cross-file PSI features.
- `PsiStructureViewFactory` and `StructureViewBuilder`/`StructureViewModel` for Structure view keyed to PSI.
- `BreadcrumbsProvider` accepting declaration PSI elements and returning hierarchy. Sticky lines are PSI-based: `StickyLinesLanguageSupport` builds supported languages from registered `BreadcrumbsProvider`s, and `PsiFileBreadcrumbsCollector` walks PSI parents with `acceptStickyElement`.

A lexer-only custom language (no `ParserDefinition` and no declaration PSI tree) has no meaningful elements for a `BreadcrumbsProvider` to accept, so it does not solve sticky lines by itself. If a custom language does have a real PSI tree, the legacy LSP4IJ breadcrumb provider can also map PSI elements to document symbols; but that is more work than using the built-in LSP collector and is only justified if PSI is needed for indexing, inspections, refactoring, etc.

### Shipping or launching `xpp-lsp.exe`

- Bundle the binary as a plugin resource (or use Gradle native variants for OS/arch-specific distributions starting with platform 2026.1+ / plugin 2.19+).
- Resolve the bundled file through `PluginPathManager.getPluginResource(pluginClass, resourceName)` on 2026.2+; `PluginManagerCore.getPlugin(...)` and related metadata APIs became internal in 2026.2. On older platforms, plugin descriptor/path APIs are still available but are becoming restricted.
- For a first iteration, prefer an explicit configurable server path (for example a plugin setting or environment variable) with a default of `E:\Dev\catpp_binaries\xpp-lsp.exe` for development. Production packaging should bundle the binary and handle a read-only plugin directory by copying/extracting to a writable per-user location if needed, setting the executable bit on POSIX.
- `LspClientDescriptor.createCommandLine()` returns a `GeneralCommandLine`; the platform starts the process over stdio (including local process handling, and EEL for remote/WSL projects). Use UTF-8 and the server's existing stdio transport.
- The current store binary is Windows-oriented (`xpp-lsp.exe`); cross-platform distribution needs binaries for each OS/arch or a clear Windows-only support statement.

### Licensing and compatibility

- RustRover and CLion are commercial JetBrains IDEs; both are free for non-commercial use and require a paid subscription for commercial use. The plugin itself does not require a separate JetBrains Marketplace license; the user needs a valid license for the IDE they run.
- JetBrains states the LSP API is available to third-party plugins at no charge and remains usable with an expired subscription since 2025.2.
- A plugin targeting both RustRover and CLion should depend on shared platform modules (`com.intellij.modules.platform`, `com.intellij.modules.lang`, `com.intellij.modules.lsp`) and avoid CLion-specific modules. Test with the plugin verifier against both products.
- RustRover 2026.3.3 build `263.9005.96`; CLion 2026.3 line builds `263.9005.81` (2026.3.2). A `sinceBuild = "253"` plugin can cover both 2026.3 IDEs, but API renames between 2025.3 and 2026.3 must be handled or the minimum raised.
- Private distribution is possible via install-from-disk ZIP or a custom plugin repository; publishing to JetBrains Marketplace requires Catpp's own EULA and review process.

## 6. Options and effort

| Option | What the user gets | Effort estimate | Main limitations |
|---|---|---|---|
| A. Stay on LSP4IJ 0.31.0 | Hover, semantic highlighting, diagnostics and other LSP4IJ features | Zero for Catpp; blocked for sticky lines | Sticky lines remain broken for plain-text/TextMate files due to the line-end/PSI path; requires upstream LSP4IJ fix or workaround |
| B. Thin native LSP plugin (`com.intellij.platform.lsp`) | All LSP server features wired by the platform, including document symbols -> File Structure, breadcrumbs and sticky lines; no custom language | Prototype: ~0.5-1 day; usable RustRover MVP with server launch/config: ~2-4 days; bundling/cross-IDE checks: +1-2 days | LSP API still evolving (2026.1.4 renames); needs plugin build/install loop; binary path/packaging work; Windows-only server initially |
| C. Full custom language plugin + PSI | Native language support: PSI, syntax highlighting, structure, sticky lines, indexes, inspections, navigation/refactoring, independent of LSP for local features | Lexer/highlighter subset: ~1-3 weeks; real X++ parser/PSI/stubs/structure: ~4-10+ weeks depending coverage | Largest maintenance and correctness burden (grammar, error recovery, stubs, index invalidation); duplicates what the LSP server already knows; still needs LSP integration for server diagnostics/hover |
| D. Hybrid custom language + LSP client | Native PSI/index features plus platform LSP features | Option C plus integration/testing | Only worth doing after Option B proves the LSP workflow and after Catpp needs PSI-based features |

Estimates are planning ranges, not measured task durations.

## 7. Risks

- **Built-in LSP API churn:** the API is public but not frozen; type and extension-point names changed in 2026.1.4. Pin target IDE versions and verify against each supported RustRover/CLion build.
- **Runtime behavior not observed in this task:** the sticky-line failure chain is confirmed from installed bytecode and LSP4IJ source, but the final endpoint was not reproduced in the running IDE. Milestone 1 must prove sticky lines in a real RustRover editor.
- **Binary distribution:** `xpp-lsp.exe` is currently at a developer path and is Windows-specific. Bundling requires resource resolution, writable extraction if needed, executable permissions on POSIX, and version synchronization with the server.
- **Duplicate LSP servers:** if both LSP4IJ and the native plugin are installed, both may attach to `.xpp` and start separate server processes. The plugin should either disable LSP4IJ for X++ or document the conflict; features such as diagnostics or highlighting could conflict.
- **Provider/settings interaction:** built-in LSP uses `LspFileBreadcrumbsCollector` and avoids the legacy provider path, but sticky lines still depend on the user's sticky-lines setting. Breadcrumb-related settings and duplicate providers should be tested with LSP4IJ installed and removed.
- **Server startup/lifecycle:** project roots, workspace folders, initialization options and server path/permissions must be handled; document symbols are queried after startup, so server failure would look like missing structure/sticky lines.
- **Compatibility policy:** RustRover and CLion are commercial products; distribution must account for IDE licensing, JetBrains Marketplace rules if published, and the need to verify builds across both products.

## 8. Recommended first milestone

**Milestone 1: minimal native LSP plugin for RustRover 2026.3.3**

Build a small separate plugin (suggested location outside this research change, for example a dedicated plugin project) that:

1. Targets RustRover `2026.3.3` (build `263`) with `com.intellij.modules.platform` and `com.intellij.modules.lsp`.
2. Registers `LspIntegrationProvider` (with the deprecated `LspServerSupportProvider` fallback only if needed for the chosen since-build) for `*.xpp`.
3. Uses a `ProjectWideLspClientDescriptor` with `isSupportedFile` for `.xpp` and `getLanguageId` returning `xpp`.
4. Launches the existing `xpp-lsp.exe` over stdio with `GeneralCommandLine`; use a configurable path/setting with a default for local development, without modifying the server or store binary.
5. Tests, in a running RustRover editor with LSP4IJ removed or disabled for the file:
   - initialize succeeds and the server stays connected
   - hover and semantic highlighting work
   - `textDocument/documentSymbol` returns the same hierarchy and structure view shows it
   - **sticky lines appear for nested X++ symbols** such as `Box.value`, `Box.get`, `main.b` and `main.x`
6. Records whether the built-in path needs any `LspCustomization` overrides for language ID, document symbols or semantic tokens.

Success criterion: sticky lines appear from `documentSymbol` in RustRover with no LSP4IJ dependency and no server changes. After that, evaluate bundling `xpp-lsp.exe`, a settings page for the server path, and CLion compatibility.

## 9. Sources and inspection artifacts

- LSP4IJ source clone: `E:\Dev\lsp4ij-ref` (tag `0.31.0` commit `54ef6fc`, main `efe3405`)
  - `src/main/resources/META-INF/plugin.xml` (`breadcrumbsInfoProvider`, structure view registrations)
  - `src/main/java/com/redhat/devtools/lsp4ij/features/documentSymbol/LSPBreadcrumbsProvider.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/features/documentSymbol/LSPBreadcrumbsRefreshListener.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/features/documentSymbol/LSPDocumentSymbolUtils.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/features/documentSymbol/LSPDocumentSymbolStructureViewModel.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/client/features/LSPBreadcrumbsFeature.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/server/definition/launching/UserDefinedBreadcrumbsFeature.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/LanguageServersRegistry.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/features/semanticTokens/viewProvider/LSPSemanticTokensStructurelessFileViewProvider.java`
  - `src/main/java/com/redhat/devtools/lsp4ij/features/semanticTokens/viewProvider/LSPSemanticTokensFileViewProviderHelper.java`
  - `src/test/java/com/redhat/devtools/lsp4ij/features/documentSymbol/TypeScriptBreadcrumbsProviderTest.java`
  - docs: `docs/LSPSupport.md` ("Breadcrumbs and Sticky Lines" section)
- Installed RustRover 2026.3.3 bytecode inspected with `javap`:
  - `com.intellij.openapi.editor.impl.stickyLines.StickyLinesCollector`
  - `com.intellij.openapi.editor.impl.stickyLines.StickyLinesLanguageSupport`
  - `com.intellij.codeInsight.breadcrumbs.FileBreadcrumbsCollector`
  - `com.intellij.xml.breadcrumbs.PsiFileBreadcrumbsCollector`
  - `com.intellij.xml.breadcrumbs.BreadcrumbsUtilEx`
  - `com.intellij.ui.breadcrumbs.BreadcrumbsProvider`
  - `com.intellij.openapi.editor.ex.EditorSettingsExternalizable$OptionSet`
  - `com.intellij.platform.lsp.impl.features.documentSymbol.LspFileBreadcrumbsCollector`
  - `com.intellij.platform.lsp.api.LspIntegrationProvider`, `LspClientDescriptor`, `ProjectWideLspClientDescriptor`
- Local config/log:
  - `%APPDATA%\JetBrains\RustRover2026.3\options\UserDefinedLanguageServerSettings.xml`
  - `E:\Dev\Catpp-try\.idea\LanguageServersSettings.xml`
  - `%LOCALAPPDATA%\JetBrains\RustRover2026.3\log\idea.log`
- Catpp server:
  - `lsp/src/server.xpp` (initialize capabilities and request dispatch)
  - `lsp/tests/fixtures/fixture.xpp` (manual document-symbol check)
- IntelliJ Platform / JetBrains docs consulted:
  - https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin.html
  - https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-dependencies-extension.html
  - https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-extension.html
  - https://plugins.jetbrains.com/docs/intellij/language-server-protocol.html
  - https://plugins.jetbrains.com/docs/intellij/plugin-compatibility.html
  - https://plugins.jetbrains.com/docs/intellij/plugin-configuration-file.html
  - https://plugins.jetbrains.com/docs/intellij/registering-file-type.html
  - https://plugins.jetbrains.com/docs/intellij/implementing-parser-and-psi.html
  - https://plugins.jetbrains.com/docs/intellij/indexing-and-psi-stubs.html
  - https://plugins.jetbrains.com/docs/intellij/structure-view-factory.html
  - https://plugins.jetbrains.com/docs/intellij/additional-minor-features.html
  - https://plugins.jetbrains.com/docs/intellij/api-changes-list-2026.html
  - https://plugins.jetbrains.com/docs/intellij/publishing-plugin.html
  - https://plugins.jetbrains.com/docs/intellij/custom-plugin-repository.html
  - https://blog.jetbrains.com/platform/2025/09/the-lsp-api-is-now-available-to-all-intellij-idea-users-and-plugin-developers/
  - https://blog.jetbrains.com/platform/2026/06/open-sourcing-the-lsp-client-api-in-intellij-idea-2026-2/
  - https://github.com/JetBrains/intellij-community/blob/master/platform/lsp-impl/src/impl/features/documentSymbol/LspFileBreadcrumbsCollector.kt
  - https://github.com/JetBrains/intellij-community/blob/master/platform/platform-impl/src/com/intellij/xml/breadcrumbs/PsiFileBreadcrumbsCollector.java
  - https://github.com/JetBrains/intellij-community/blob/master/platform/platform-impl/src/com/intellij/openapi/editor/impl/stickyLines/StickyLinesLanguageSupport.kt
  - https://www.jetbrains.com/help/rust/register.html
  - https://sales.jetbrains.com/hc/en-gb/articles/18950890312210-The-free-non-commercial-licensing-FAQ

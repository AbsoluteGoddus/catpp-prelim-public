# 11 — Token and AST dump formats

Status: `[proposed]`. The exact formats are not agreed yet. This file plans
them and records an experiment with two local models (granite4.1:3b and
granite4.1:8b) that had no chat memory.

## Goals

The same dumps serve two readers:

1. **Humans** — debugging, reading a tree, and diffing golden test files.
2. **AI agents** — tools that must find a node, read its span and its
   fields, and make a precise edit or a test comparison without guessing.

These goals pull in different directions. Humans want a small, aligned,
tree-shaped text with no repeated keys. Agents want explicit ids, explicit
parent/child links, one node per line, a fixed field order, a format version,
and values that never need guessing (quotes, escapes, numbers).

Decision: keep **two views of the same data**:

- **Human view** — the default for `--dToken` and `--dAST`.
- **Agent view** — machine-first lines. Selected by a CLI flag (see
  "Selecting a view" below; the flag spelling is `[open]`).

Both views are generated from the same in-memory data (token array and AST
with node ids). The AST dump is the public AST (see `07-macros-apex.md`), so a
macro, a test and an agent all see the same nodes.

## Shared rules (both views, both dumps)

- UTF-8 text, LF line endings, exactly one trailing newline.
- One header line at the top, starting with `#`, with: format name and
  version, dump kind (`tokens` or `ast`), and the source file. Header lines
  do not count in golden diffs of the body but are part of the file.
- **Span text:** `L:C-L:C`, 1-based line and column, start inclusive, end
  exclusive. Example: `2:26-2:34`. No spaces around the dash.
- **Multi-file input:** dumps list files in load order. Each file has its
  own header line and its own body. Token ids and node ids are unique per
  file dump (ids start at 1).
- **Determinism:** the same input gives byte-identical output. No map
  iteration order, no timestamps, no absolute paths (paths relative to the
  input file or the working directory).
- **Goldens are stable:** a change to the format version changes the header;
  new fields are added at the end of a node's field group.
- **Escaping:** every string value is printable ASCII without raw newlines.
  The human view uses the source form with `\n`, `\t`, `\"`, `\\`. The agent
  view uses JSON string escaping, so any line stays one line.

## Token dump

Input: the full token array. Includes the `TkBoF`/`TkEoF` boundary tokens,
comments and whitespace as trivia (attached to the next token, see below).
The token index is the position in the array.

Trivia (comments and blank lines) is kept, because macros and agent tools
must be able to preserve formatting. In both views a token with leading
trivia prints the trivia in a separate `leading` field; the human view puts
it in parentheses after the span, the agent view as an escaped JSON string.

### Human view (TOKEN-A class)

Aligned columns, readable by eye:

```text
# catpp tokens v1 file=test.xpp
    idx  kind    span         value
    1    ident   1:1-1:7      struct
    2    ident   1:8-1:13     Point
    3    punct   1:14-1:15    {
```

- `kind` is a short stable word: `ident`, `int`, `float`, `string`, `char`,
  `punct`, `keyword` (if the lexer splits keywords), `error`, `bof`, `eof`.
- `value` is the lexeme as written, column-aligned. Empty for tokens with
  no value (`bof`, `eof`).

### Agent view (TOKEN-B class)

One token per line, tab-separated, header line first, no padding:

```text
# catpp tokens v1 agent file=test.xpp
idx	kind	span	value
1	ident	1:1-1:7	struct
2	ident	1:8-1:13	Point
```

- Tabs separate fields. A `\t` in a value is escaped as `\t`, so the tab
  count is always the same.
- Adding a field appends a column.

## AST dump

Node ids are 1-based and assigned in pre-order (parent before children, in
source order). The same id appears in both views, so a human can quote an id
from the agent view or the reverse.

### Human view (indented tree)

```text
# catpp ast v1 file=test.xpp
module test  @1:1-3:62
  struct Point  @1:1-1:35
    field x: i32  @1:16-1:21
    field y: i32  @1:23-1:28
  function len2(p: Point) -> i32  @2:1-2:54
    param p: Point  @2:11-2:18
    return  @2:22-2:52
      binary *  @2:36-2:49
        binary +  @2:36-2:41
          member .x  @2:26-2:34
```

Rules:

- Two spaces of indent per depth level.
- One line per node: node kind, a short human summary (names, types,
  operator), then `@span` at the right (no fixed column; two spaces before
  `@`).
- No ids by default (they are noise for humans). An option, or the agent
  view, gives them.
- Lists of same-kind items (fields, params, statements, cases) are just
  children at the same indent.
- Trivia is not printed in the AST human view; it is in the token dump.

### Agent view (JSON Lines)

One JSON object per node, written in pre-order (parent line before its
children), one line per object, no pretty printing:

```text
# catpp ast v1 agent file=test.xpp
{"id":1,"kind":"module","span":"1:1-3:62","parent":null,"name":"test"}
{"id":2,"kind":"struct","span":"1:1-1:35","parent":1,"name":"Point","children":[3,4]}
{"id":3,"kind":"field","span":"1:16-1:21","parent":2,"type":"i32","name":"x"}
{"id":4,"kind":"field","span":"1:23-1:28","parent":2,"type":"i32","name":"y"}
{"id":5,"kind":"function","span":"2:1-2:54","parent":1,"name":"len2","children":[6,7]}
{"id":6,"kind":"param","span":"2:11-2:18","parent":5,"type":"Point","name":"p"}
{"id":7,"kind":"return","span":"2:22-2:52","parent":5,"children":[8]}
{"id":8,"kind":"binary","span":"2:36-2:49","parent":7,"op":"*","children":[9,11]}
```

Rules:

- Fixed key order: `id`, `kind`, `span`, `parent`, `children` (only when
  the node has children), then node fields in a fixed per-kind order.
- `parent` is explicit, so a tool can walk up without re-parsing the tree.
  `children` is explicit, so a tool can walk down. Both are present on
  nodes that have them.
- `kind` is lowercase snake_case, the same words in both views:
  `module`, `struct`, `field`, `function`, `param`, `return`, `binary`,
  `call`, `member`, `ident`, `literal`, ...
- A literal value is typed: `"value":3` for numbers, `"value":"x"` for
  strings.
- Every node keeps a span. Generated nodes (from macros later) add
  `"expanded_from"` with the call-site span.

### Node coverage (both views)

All nodes of the v0 subset: modules (nested), structs, fields, enums, enum
structs and variants, functions, params, globals, extern blocks, extensions
and extend, `let`/decl statements, assignments, `if`/`else`, loops, `switch`
and cases, `return`, `break`, `continue`, labels, `goto`, `using`, every
expression kind, type references, and error nodes from error recovery
(`"kind":"error"` with the message). Comments and doc comments exist only in
the token dump.

## Selecting a view

The agreed CLI has `--dToken` and `--dAST` and no format flag. Proposals:

- **Option A:** a separate flag `--dFormat=human|agent` (default `human`).
- **Option B:** a value on each dump flag: `--dAST=agent`.
- **Option C:** human view goes to the agreed target (`-o`, or the side file),
  agent view goes to a second file `<stem>.ast.agent.txt` when a flag such
  as `--dAST-agent` is given.

The experiment below does not depend on this choice. `[open]` for the user.

## Experiment: what the local models said

Two fresh `ollama run` calls, no chat history, same prompt. The prompt gave
one small 3-line X++ program and four AST candidates:

1. indented human tree with spans,
2. JSON Lines with ids, parent and children,
3. S-expressions, one node per line,
4. indented tree with a numeric id and `key=value` on every line,

and two token candidates: TOKEN-A (aligned columns) and TOKEN-B (TSV with
header).

Results:

| Question | granite4.1:3b | granite4.1:8b |
|---|---|---|
| AST for humans, best | 1 (tree + spans) | 1 (tree + spans) |
| AST for humans, 2nd | 4 (ids + key=value) | 4 |
| AST for humans, worst | 2 (JSON Lines) | 2 (JSON Lines) |
| AST for agents, best | 2 (JSON Lines) | 2 (JSON Lines) |
| AST for agents, 2nd | 4 | 4 |
| AST for agents, worst | 1 (tree) | 3 (S-expressions) |
| One format only | 2, with span per node | 2, with `parent` per node |
| Tokens for humans | TOKEN-A | TOKEN-A |
| Tokens for agents | TOKEN-B | TOKEN-B |
| Missing for agents | stable id (the candidates they saw used spans only) | explicit `parent` |
| Noise for humans | deep indentation | `idx` column in tokens |

What the two models agree on:

- Humans get the indented tree. JSON Lines is the worst for humans.
- Agents get JSON Lines with ids. The indented tree without ids is weak for
  agents.
- Tokens: aligned columns for humans, TSV for agents.
- Missing for agents: explicit `parent` links. (3b also asked for stable
  ids; candidate 4 already had them, candidate 1/2 did not.)
- Noise for humans: the token `idx` column and long indentation.

Limits of the experiment: two small models, one program, one prompt. They
served as an independent blind review, not as a benchmark. The proposal
above follows the parts both models agreed on, with explicit `parent` and
`children` in the JSON Lines view and the stable id in both views.

## Open questions

- CLI spelling for the agent view (Option A, B or C above).
- Exact spelling of `kind` words: plain words (`ident`, `punct`) or the
  lexer enum names (`TkIdentLiteral`). Proposal: the short words, with a
  fixed table in `error-catalog.md`-style doc when the lexer is written.
- How much trivia the token dump shows: leading trivia only (proposal), or
  also a trailing-trivia field.
- Does the human AST view need a mode with ids (for matching the agent
  view)? Proposal: yes, a small flag or the `--dFormat` value `human-ids`.
- Should the dumps include a source hash, so an agent can confirm that a
  dump matches the file it has? Proposal: yes, `sha256=` in the header.

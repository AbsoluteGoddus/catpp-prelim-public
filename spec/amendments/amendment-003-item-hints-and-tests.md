# Amendment 003: Item hints and tests

**Amends:** section 19.2 (hardware and layout) and section 20 (command line and tooling, including 20.4 and 20.5). Where they disagree, this amendment applies. Commands and options stay as section 20 defines them.

## Item hints

A hint begins with `#` and may take arguments: `#name` or `#name(args)`.

- A hint written before an item applies to that item.
- Arguments must be literals wherever a hint affects what gets built.
- An unknown hint, or wrong arguments, is an error.
- `@name: value;` remains for module settings only.

```cpp
#packed
struct Header { u8 tag; u32 length; };
```

## Tests

`#test` marks a function as a test.

```cpp
#test
void parses_digits() { ... };

#test("divide rejects zero")
void divide_zero() { ... };

#test(["parses_digits"])
void parses_expression() { ... };

#test("evaluates a sum", ["parses_digits", "divide rejects zero"])
void eval_sum() { ... };
```

- The name is the string if given, otherwise the function name. Test names must be unique.
- The list names tests that are preconditions. An unknown name or a cycle is an error.
- Preconditions run first. If one fails or is skipped, its dependents are reported as skipped.

## Lazy test runs

A test that passed is not run again until something it depends on changes.

- Its cache key covers the test, every function, type, constant and clause it can reach, its comptime results, the compiler version, build options, backend and target.
- Where a call goes through a function pointer, lambda or extension handle, every possible target counts.
- Only passes are cached. Failed and skipped tests are considered again on the next run.
- A cached pass satisfies a precondition.
- Results are reported as passed, failed, skipped or cached.
- `--no-cache` runs everything.

### Outside inputs

The compiler cannot see changes to files, the network, the clock, the environment or external libraries. A test that can reach C code, inline assembly, `volatile` access or thread creation is therefore **always run**, with two exceptions:

- `#pure` on an `extern("C")` declaration states that its behaviour depends only on its arguments. The author is responsible for that claim.
- `#reads("path", ...)` on a test declares files it reads. Their contents become part of the cache key, and file access to them does not force a rerun. The author must list every file read.

## Open

- How `#reads` is checked against what a test actually opens.
- How `#pure` covers the standard library's own C calls.

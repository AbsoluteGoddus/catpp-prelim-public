# 03 — Allocators

Status: `[agreed]` Catpp uses allocators from the first day. v0 defines one
concrete allocator (`Arena`) and two generic contracts (extensions), in the
same style as rXPP extensions:
`extension Allocator { ... };` and `extend Arena by Allocator;`.

## Why

Catpp is a compiler and interpreter. It allocates tokens, AST nodes, types and
runtime values constantly. Passing an allocator makes memory choice explicit,
avoids a hidden global heap, and lets the interpreter run inside a compiler
that already has an arena.

## Concepts

- **Allocator contract** (`Allocator` extension): the basic allocation
  interface. Every allocation in Catpp goes through it. It is declared as an
  X++ `extension` in the rXPP style: sections `require`, `provide`, `define`,
  and `extend Concrete by Allocator;`.
- **Retrying contract** (`RetryingAllocator` extension): a second, separate
  contract for retrying. It requires the methods of `Allocator` and adds
  methods that try more than once before they report failure. The name is
  `[proposed]`; the split is `[agreed]`.
- **Arena**: the only v0 implementation. It gets large blocks and hands out
  memory by bumping a pointer. It has no per-object free. All memory is
  released at once with `reset`.
- **Compile-time extension**: the contracts are extensions applied to concrete
  allocator types. Dispatch is at compile time (monomorphized), not through
  function-pointer tables. A runtime-polymorphic allocator can be added later.

## Result type

`[agreed]` The allocation result uses the generic result type from
`code/return.xpp`:

```xpp
// libAether::v0
enum struct Result<T: type, E: type> {
    Success { T val; };
    Error { E err; };
};

enum struct AllocatorError {
    OutOfMemory { };
    // More variants later (for example bad alignment or bad size).
};
```

An allocation returns `Result<u8*, AllocatorError>`. Callers must switch on
the result. A path that uses the pointer after `Error` is a compiler error
where the compiler can see it.

## Contracts

`[agreed]` The interface has two contracts. Names and signatures below are
`[proposed]` with the draft names kept.

```xpp
// libAether::v0::alloc
extension Allocator {
    require: {
        // One attempt. Returns zeroed memory with the given size and alignment.
        // Failure is reported through the result type, not a bare null.
        Result<u8*, AllocatorError> alloc(usize size, usize align);
        bool resize(u8* old_ptr, usize old_size, usize new_size, usize align);
        void free(u8* ptr, usize size, usize align);
    };
    provide: {
        // Default frees each allocation. Arena overrides it (all memory at once).
        void reset();
    };
    define: {
        // Typed helpers built on the required methods and on sizeof/alignof.
        // Fixed: every allocator gives the same result for the same type.
        Result<T*, AllocatorError> alloc_type<T: type>(usize count);
        // create<T>, destroy<T> come later.
    };
};

extension RetryingAllocator {
    require: {
        // The methods of the Allocator contract.
        Result<u8*, AllocatorError> alloc(usize size, usize align);
        bool resize(u8* old_ptr, usize old_size, usize new_size, usize align);
        void free(u8* ptr, usize size, usize align);
    };
    provide: {
        // Up to ALLOC_RETRY_ATTEMPTS calls to alloc before Error is returned.
        Result<u8*, AllocatorError> alloc_retry(usize size, usize align);
    };
    define: {
        // Typed helper over alloc_retry.
        Result<T*, AllocatorError> alloc_type<T: type>(usize count);
    };
};

struct Arena {
    u8* current_block;
    usize used;
    usize capacity;
    // owned block list later
};

extend Arena by Allocator;
extend Arena by RetryingAllocator;
```

Notes:

- rXPP does not have "extension extends extension" syntax yet. Today the
  retrying contract lists the same raw methods in its `require` block. The M0
  probe checks whether that works and what rXPP needs.
- A type that uses the retrying contract also uses `Allocator`. A function
  that allocates once takes `Allocator&`; a function that must retry takes
  `RetryingAllocator&`.

## Mitigation

`[agreed]` Allocation failure uses a **result type + compiler error +
mitigation attempts**. Mitigation is not part of the basic `Allocator`
contract. It lives in the retrying contract's `provide` methods.

- `Arena.alloc` makes **one** attempt. If it can, it grows with a new block
  (that is its normal behavior, not a retry). If not, it returns
  `Error(AllocatorError::OutOfMemory)`.
- `RetryingAllocator.alloc_retry` calls `alloc` up to N times. N is a
  comptime global in `libAether::v0::alloc`:

```xpp
comptime u32 ALLOC_RETRY_ATTEMPTS = 3; // draft value
```

- If every attempt fails, the caller gets `Error` and reports an
  out-of-memory compiler error. The compiler stops cleanly. The interpreter
  reports a runtime error with its own code.
- `comptime` globals are "later" in the v0 subset table. Catpp can use them
  because rXPP offers them; they are not part of what Catpp v0 supports for
  input programs.

Arena rules:

- `free` is a no-op for an Arena.
- `resize` can only grow the last allocation in place; otherwise it allocates
  and copies.
- `reset` returns the arena to its start state (all memory freed at once).
- Zeroing is part of the contract so results are deterministic.
- Block growth policy (first block size, growth factor) is `[proposed]`:
  first block 64 KiB, each next block 2x the last; a request larger than the
  block capacity gets one exact-size block.

## Rules for Catpp code

1. Any function, struct or method that allocates takes an `Allocator&` (or
   `RetryingAllocator&` when it retries) or a concrete arena. No hidden global
   allocator.
2. No direct calls to C `malloc`/`calloc`/`realloc`/`free` outside the Arena
   implementation. The Arena itself uses them through `extern("C")`.
3. Long-lived data (AST, types) uses the **compiler arena** for the whole
   compilation. Data for one pass uses a **temporary arena** that is reset
   after the pass.
4. Interpreter values use a **program arena** owned by the interpreter run.
   A run can be thrown away at once. No reference into a reset arena.
5. Strings and arrays returned across a function boundary document which
   allocator owns them.
6. `alloc` is checked. No path may use a pointer after a failed result.

## Open questions

- `[proposed]` Alignment rule: explicit `align` parameter in raw `alloc`,
  inferred from the element type in typed helpers.
- `[proposed]` Default values: `ALLOC_RETRY_ATTEMPTS = 3`, first Arena block
  64 KiB, 2x growth.

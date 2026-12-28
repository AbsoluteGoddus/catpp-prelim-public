# Runtime functions called from comptime code

Question: when comptime code calls a normal runtime function, does that function run at compile time?

## What v0 does today

The comptime pass folds a call only when the callee itself is marked `comptime`
(or `lax comptime`) and all arguments are constants. A plain runtime function
is never folded at its call site: a call from runtime code to a runtime function
stays a runtime call, and a top-level comptime initializer that calls only
runtime functions is not evaluated at compile time (it fails the constant
check, or stays as a runtime value where that is allowed).

Inside the body of a `comptime` function, however, the interpreter evaluates
whatever it reaches at compile time. That includes calls to plain runtime
functions: the callee is registered in the interpreter table regardless of its
`comptime` flag, so `comptime u32 f(u32 x) { return helper(x); }` runs `helper`
in the interpreter while the compiler is running.

Consequences today:

- A runtime function reached through a comptime function body runs at compile
  time with interpreter semantics, even if it uses runtime-only constructs
  (globals, pointers, FFI). It only works for the constructs the interpreter
  supports; anything else fails during comptime evaluation.
- Such a function may print or mutate comptime state while the compiler runs.
- A direct call to a runtime function from comptime code (outside a comptime
  function body) is not folded; v0 has no "evaluate this runtime function"
  path.

## What it should do

v0 should keep the rule simple and explicit:

1. Only functions marked `comptime` (or `lax comptime`) are folded at their
   call sites from runtime code.
2. A `comptime` function may call a plain runtime function from its body. That
   call runs at compile time in the interpreter, but only if the called
   function is compile-time safe (no runtime globals, no FFI, no pointers to
   runtime storage). This is the same restriction that already applies to
   calls between comptime functions, extended to the callee's body.
3. A direct call to a plain runtime function from a comptime context outside a
   comptime function body should be diagnosed with a clear error ("runtime
   function cannot run at compile time; mark it comptime or move the call into
   a comptime function"), instead of silently not folding or failing with a
   generic constant error.
4. `lax comptime` remains the escape hatch for functions that must exist at
   runtime and also fold for constant arguments. A plain runtime function
   should not become foldable just because its arguments happen to be
   constants.

Optional follow-up if users want to fold pure runtime helpers without
duplicating them: introduce an attribute such as `@comptime` on a plain
function, or let the compiler fold a runtime function only when it has no
side effects and no runtime-only dependencies. For v0, an explicit diagnostic
plus the comptime-body rule is enough and matches rXPP demo7, where `square`,
`add` and `announce` are marked explicitly and only `add` is `lax`.

## Test

`tests/ct_runtime_callee_c` and `tests/ct_runtime_callee_i` check the body
rule. A `comptime` function calls a plain runtime function `triple`. The call
runs at compile time in the interpreter, and the folded value is 13 in both
backends.

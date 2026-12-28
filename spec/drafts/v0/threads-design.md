# Threads and thread safety — v0 design note

Status: `[implemented]` Native rewrite on branch `threads-native`.

## 1. Surface

The API lives in module `libAether::async`, under
`include/libAether/async/`:

- `Thread<F>` with `launch()`, `wait()`, `pause()`, `resume()`,
  `terminate()` and `yield()`. `wait()` returns the entry result
  (`fn_result<F>`); for a `void` entry its return type is `void`.
- `thread_create<R, Ts...>(entry, args...)` returns `Thread<R(Ts...)>` for a
  captureless function or lambda and any number of arguments. The compiler
  expands the `Ts...` type pack; AetherC lowers each call to a typed context
  and trampoline. Arity 0..15 is supported.
- `Mutex` with `lock()` and `unlock()`.
- `AtomicI32` and `AtomicI64` with `load()`, `store(v)` and `add(v)` (`add`
  returns the new value).

```xpp
@static_include: ["../../include/libAether/async/Thread.xpp"];

i32 worker(i32 x) { return x + 1; };

i32 main() {
    let t = libAether::async::thread_create<i32, i32>(&worker, 41);
    t.launch();
    return t.wait(); // 42
};
```

Thread state is private: `Thread` holds one private `void* state` pointer
that users never read. `ThreadState` is owned by the library module and
allocated with `calloc`.

## 2. Implementation

The thread logic is X++ under `include/libAether/async/`:

| File | Contents |
|---|---|
| `Os.xpp` | Bodyless `extern("C")` declarations for Win32 and C runtime functions, plus small X++ helpers (`ThreadState`, lock/wait wrappers, TLS slot, fatal error text). |
| `Thread.xpp` | `Thread<F>`, the single variadic `thread_create<R, Ts...>` template, launch/wait/pause/resume/terminate logic, `async_thread_new` and `async_thread_checkpoint` helpers. |
| `Mutex.xpp` | `Mutex` over an inline zero-initialized `SRWLOCK`. |
| `Atomic.xpp` | `AtomicI32`/`AtomicI64` over Win32 `Interlocked*` operations. |

The only C declarations are bodyless `extern("C")` OS/library entries from
`Os.xpp`. Generated C receives prototypes for those declarations; there is
no C helper header and no C logic for threads. The AetherC backend generates
only typed context structs, entry trampolines and state allocation calls for
`thread_create`, plus `fn_result<F>` type extraction and comptime
`fn_is_void<F>()` folding. The interpreter keeps its deterministic deferred
thread model and Mutex/Atomic no-op simulation.

Thread start, pause, resume, terminate and checkpointing use a shared
`ThreadState` with an SRWLOCK and a Win32 condition variable. Checkpoints run
at function entry and loop/block boundaries in generated code and call
`async_thread_checkpoint()`. TLS stores the current thread state for
self-wait detection (`R1009`) and termination. The generated C calls these
X++ helpers by their mangled C names; all `extern("C")` declarations stay
bodyless.

## 3. Safety model

Nothing is shared unless it is passed. There is no automatic locking and no
race detector in v0. Globals, pointers, references and `&` captures are
shared when passed to threads; protect them with `Mutex` or `Atomic`.
`Arena` and TL collections are not synchronized. The interpreter is
single-threaded and runs deferred thread bodies when `wait()` is called.

## 4. Errors

- `E3004`: capturing lambda used as a thread entry.
- `E4005`: thread work at compile time (threads, mutexes and atomics).
- `R1008`: `wait()` on an already joined thread.
- `R1009`: a thread calls `wait()` on itself.
- `R1010`: null thread, launch twice, launch after finish, wait before launch.

AetherC runtime errors print `runtime error[Rxxxx]: message` to stderr and
exit with status 1; the interpreter reports the matching runtime error code.

## 5. Interpreter

`launch()` records the thread; `wait()` runs the deferred entry once and
returns its result. `pause()`/`resume()`/`terminate()` update the simulated
state, `yield()` is a no-op, and `Mutex` lock/unlock are no-ops in runtime
code. Comptime calls still report `E4005`.

# Amendment 012: Variadic runtime arguments (`Ts args`)

**Amends:** the generics and variadic-packs rules. Where they disagree, this amendment applies. The owner defined this rule directly; no new decision is needed.

## Declaration

A function or method with a variadic type-array parameter `<Ts: type[]>` can declare one value parameter with the bare type name `Ts`, with no dots after it:

```xpp
u32 sum<Ts: type[]>(Ts args) {
    return args[0] + u32(args[1]);
};
```

The parameter is a pack. It must have a type-array generic parameter as its type; `Ts... args` is not the form for a runtime pack.

## Call rule

A call passes one runtime value per type in `Ts`:

```xpp
sum<u32, i32>(10u32, 20)
```

- Element `n` of the value list must have type `Ts[n]` under the normal conversion rules.
- The number of runtime arguments must equal the number of types in `Ts`.
- An empty type pack is allowed. `Ts: type[]` does not require a type.
- With an empty pack, `Ts.length` and `args.length` are `0`, `args` has no parameters, and `args[0]` or `Ts[0]` is an out-of-range compile error. A cloned function has no pack parameters, and `args...` expands to nothing.
- Non-empty pack type arguments are inferred from the runtime argument values. A call such as `printf("... %i", 1)` infers `Ts = (i32)` and selects the pack overload. Explicit type arguments such as `printf<i32>("... %i", 1)` are allowed and must keep working.
- A call with zero pack values can also infer an empty pack, without writing `<>`. When a plain non-template overload with the same name and call arity exists, that plain overload wins over the pack with an empty pack, as in C++ overload resolution. The empty pack is selected only when the pack overload is the only candidate.
- Explicit `<>` keeps working: `f<>()` selects an empty pack even if a plain overload with the same name exists. A plain call with zero type arguments still matches a plain overload first.

## Body rule

Inside the body, `args` is an array whose element `n` has type `Ts[n]`:

- `args[n]`, with a constant or comptime-known index, has type `Ts[n]`.
- `args.length` is the number of elements in the pack.
- `args[n] = value` updates element `n` and uses the type `Ts[n]`.

A type array itself exposes `.length` as a comptime value equal to the number of types in the pack. `Ts.length` works for a type array `Ts` (`type[]` or `types[]`) in comptime functions, type functions, emit templates and block traits. `args.length` gives the same number because `args` has type `Ts`.

## Forwarding

A variadic function forwards its pack with `Ts...` in the type argument list and `args...` in the value argument list:

```xpp
u32 relay<Ts: type[]>(Ts args) {
    return sum<Ts...>(args...);
};
```

The call forwarding spelling is `other<Ts...>(args...)`. It works in the interpreter, AetherC and the IR-to-C path, in `safe` as well as `lax` code, and in `comptime` functions where the types are known.

## Thread library

`include/libAether/async/Thread.xpp` declares `thread_create` with `Ts args`:

```xpp
pub Thread<R(Ts...)> thread_create<R: type, Ts: type[]>(R(Ts...) entry, Ts args)
```

`thread_create<R, Ts>(entry, args...)` uses this general variadic rule for its runtime arguments, including the empty pack `thread_create<...>` rule. `thread_create` is not a special case for empty packs.

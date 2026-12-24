# 1760. `Type.name(x)` calls a type's own method when a trait's has the name too

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** Kaleb (approved "allow it", #2764); the details by AI (delegated, ADR 0076)
- **Topic:** 10 — Traits/interfaces
- **Spec rules:** `trait.res.3` ([10-traits.md](../spec/10-traits.md))

## Context

A type may have a method of its own and implement a trait with a method of the same name. `x.name()` is ambiguous
(`trait.res.1`) and `Trait.name(x)` calls the trait's, but nothing called the type's own. The native build refused
such a program (#2764).

## Decision

`Type.name(x, ...)` calls the type's own method on `x` (`trait.res.3`), only when a trait's method of the name
exists; otherwise it stays the error it was (`trait.method.4`). Imported types use `mod.Type.name(x)`. `x.name()`
and `Trait.name(x)` mean what they did. The standard traits are left out, as in `trait.res.2`.

Natively the own method is renamed before lowering and the call becomes a method call on `x`, so traits, generics
and `any` still find the trait's method under `Type.name`. Stack traces show `Type.name`. `mod.Trait.name(x)`, which
the checker accepted and the native build did not, now builds.

## Rejected alternatives

- **`Type.name(x)` for every method.** A second way to write every method call, where `x.name()` already says it.
- **Own methods win in `x.name()`.** Adding an `impl` would change what a call elsewhere means, against
  `trait.res.1`.
- **Keep the error and rename.** A type from another package can't be renamed to fit a trait.

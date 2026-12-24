# 1760. `Type.name(x)` calls a type's own method when a trait's has the name too

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** Kaleb (approved "allow it", #2764); the details by AI (delegated, ADR 0076)
- **Topic:** 10 — Traits/interfaces
- **Spec rules:** `trait.res.3` ([10-traits.md](../spec/10-traits.md))

## Context

A type may have a method of its own and implement a trait with a method of the same name. `x.name()` is ambiguous
(`trait.res.1`) and `Trait.name(x)` calls the trait's, but nothing called the type's own (#2764).

## Decision

`Type.name(x, ...)` calls the type's own method on `x` (`trait.res.3`), only when a trait's method of the name
exists; otherwise it stays the error it was (`trait.method.4`). Imported types use `mod.Type.name(x)`. `x.name()`
and `Trait.name(x)` mean what they did. The standard traits are left out, as in `trait.res.2`.

Natively such a type already builds: the type's own method keeps the key `Type.name` and each trait's has one of its
own (#2764), so `Type.name(x)` lowers to a call of the plain key on `x`.

## Rejected alternatives

- **`Type.name(x)` for every method.** A second way to write every method call, where `x.name()` already says it.
- **Own methods win in `x.name()`.** Adding an `impl` would change what a call elsewhere means, against
  `trait.res.1`.
- **Keep the error and rename.** A type from another package can't be renamed to fit a trait.

# 1749. A type parameter clashes only with names its own module can use

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); no syntax change. It accepts more programs and changes the meaning of none
- **Topic:** 2 — Type system
- **Spec rules:** [gen.decl.2](../spec/09-generics.md)
- **Amends:** [ADR 1179](1179-checker-rough-edges-optional-branches.md) (its gen.decl.2 point)

## Context

`gen.decl.2` forbids a type parameter with the name of a type in scope. The checker compared every parameter with every
type of the whole program, so `struct K` in a program was an error as soon as the standard library had an `fn f[K](...)`.
ADR 1179 moved the report from a library line to the program's type and advised a new name. Issue #3282 is the case it
left: which names are taken depends on the library's private spelling, and a new library function can break a program
that compiled. The same held for a generic function in a module the program imports.

## Decision

A clash is counted only against the items that an unqualified name at the parameter can mean: those of its own module and
of the prelude. `struct T` with `fn first[T](...)` in the same module stays an error, reported at the parameter.
A program's `struct K`, `enum V` or `trait T` compiles, and `ordcoll.OrdMap[int, K]` works with it.

## Options considered

- **Keep the error of ADR 1179:** rejected. The program is not ambiguous; the author can't know the reserved letters.
- **Reserve the one-letter capitals for parameters:** rejected. It refuses programs for a habit, and the library also has
  longer parameter names.
- **Rename the library's parameters to unusual names:** rejected. Signatures are read by people and agents, and imported
  modules would keep the fault.
- **Let a parameter shadow a type of its own module:** rejected. One name would mean two things in one file.

## Consequences

- `compiler/check/{paramclash,checker,expr}.ail`. Cases `trait_named_like_param`, `packages/type_named_like_module_param`;
  the mistakes pair `type_named_type_param` now holds the clash that remains.
- A program that had renamed its type still compiles.

# 1776. A generic type that grows itself is an error

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 9 — Generics
- **Spec rules:** gen.decl.3
- **Issue:** #3414

## Context

Native code holds one copy of a generic declaration per type argument. `struct Nest[T]` with a field
`List[Nest[List[T]]]` passed `ail check`, and the build then made `Nest[int]`, `Nest[List[int]]`,
`Nest[List[List[int]]]` and so on until memory ran out, with no message. An enum and a function
(`fn deep[T](x T, n int)` calling `deep([x], n - 1)`) did the same.

## Options considered

### Option A — an error at the declaration (chosen)
- **Pros:** `ail check` says it, at the field, before any build; the rule is exact for types: a cycle of uses
  in which one type argument is more than the bare parameter.
- **Cons:** the function form needs the type arguments of each call, which the declaration check does not have,
  so it is caught when the program is built.

### Option B — only a limit in the build
- **Pros:** one place covers types and functions.
- **Cons:** `ail check` and the editor stay silent; the message can only point at the declaration, not the use.

### Option C — run such types without one copy per argument
- **Pros:** the program would compile.
- **Cons:** needs values that carry their type at run time, a second way to compile generics (gen.impl.1
  allows it, nothing implements it); no program in the tree or the apps has asked for it.

## Decision

`gen.decl.3`: the checker builds a graph with one node per type parameter of each generic struct and enum.
A use `E[.. A ..]` inside `D` is an edge from each parameter of `D` that `A` mentions to the parameter of `E`
that `A` fills; the edge grows when `A` is more than the bare parameter. A growing edge on a cycle is an error
at that use. The lowering also refuses a type or function instance whose name holds more than 200 `[`, which
stops the function form and any build that skipped the check.

## Rationale

AI understanding first: a build that never ends tells an agent nothing, and one diagnostic at the field names
the cause and the repair. The check costs a walk over the generic declarations.

## Consequences

- New file `compiler/check/gennest.ail`, one call in `collect_types`; a guard in `compiler/mir/lower_generic.ail`.
- No file under `std/`, `tests/cases/`, `examples/` or the compiler reports the rule.
- The function form is reported as `native.subset.1` naming gen.decl.3, at the function.

## Rejected alternatives

Options B and C above. A depth limit alone (B) stays as the backstop only.

# 1666. `app.EventKind` may gain variants, and a `match` on it ends with `_`

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** the app toolkit and `match`
- **Spec rules:** std.app.53, amends expr.match.3 and expr.match.5

## Context

`std.app` keeps gaining event kinds (`Compose`, `Open`). An app that names every
kind stops building at each one (`expr.match.2`), though it has nothing to do with
the new kind (kksimp/ail#2868). The language pushed apps into this: a `_` arm on an
enum warns (`expr.match.3`), and a `_` after every current variant is an error
(`expr.match.5`), so there was no quiet way to be ready for a new kind.

## Options considered

### Option A: a list of growing std enums in the checker (chosen)
- **Pros:** no syntax; the advice turns round exactly where it was wrong; one fix.
- **Cons:** the list is in the compiler, so only std enums can use it.

### Option B: a marker on the enum's declaration
- **Pros:** packages could use it for their own enums.
- **Cons:** new syntax for one enum today; needs the designer's approval.

### Option C: make a `match` without `_` an error
- **Pros:** no app can be broken by a new kind.
- **Cons:** itself breaks every app that lists the kinds.

## Decision

`app.EventKind` is a growing enum. On one, `_` never warns and is never redundant
after variant arms, a `match` with no `_` warns (`expr.match.3`, silenced by
`@allow` as before), and the fix for missing cases is one `_ => todo` arm. A module
of std itself doesn't get the warning, as it is built with its own variants.

## Consequences

- An app that takes the fix once keeps building when std.app adds an event kind.
- Another std enum joins by one line in `compiler/check/growing.ail` and a spec rule.

## Rejected alternatives

- Option B: worth it only when a package needs it; the list can become the marker.
- Option C: it causes the break it is meant to stop.
- Freezing `EventKind` and sending new events under one `Other(name)`: apps would
  compare strings, which ADR 1068 moved away from.

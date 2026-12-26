# 1355. A `none` local read with an `else` fallback takes its type from the fallback

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 4 — Types; AI understanding
- **Spec rules:** [type.opt.9](../spec/04-types.md) (extended)
- **Amends:** [ADR 1198](1198-none-local-typed-by-its-other-operand.md) (what fixes the type of a `none` local)

## Context

Optional typing is the one first-draft cause that kept its size across both paid runs (6 trials of 232, then 6 of
80; the A0 note of 2026-11-21). ADR 1198 covered `best == none or v > best`. A probe of 40 first-draft forms on
main f9b9e74c (2026-11-29) found the same loop written with a fallback still fails:

```ail fragment
words := ["a", "list"]
mut best := none
for w in words
    if w.len() > (best else "").len()
        best = w
```

`best else ""` is read before the first assignment, so it was type.opt.9. The fallback states the type as
plainly as the other operand of a comparison does. The probe also found a checker trap: `c = c else 5` on a
`none` local indexed the pending list after the value's check had removed the entry.

## Decision

- **type.opt.9, extended:** a `none` local with no type yet, read as `x else d`, takes the type `T?` when the
  fallback `d` is a literal (with an optional `-`) or another local of a known type `T`. This is the type its
  first assignment `x = d` would give.
- `x else return`, an `else` block, and a fallback that is any other expression (a call, an operator) leave the
  local untyped: the error is type.opt.9 as before. Its help now names the three forms that work: an assignment,
  a fallback, and the `none` test.
- `x = x else d` is typed by the same rule before the target is read. An assignment whose value reads the local
  in any other way is checked as any other use; it no longer traps the checker.
- The native lowering does the same in `lower_else` (`compiler/mir/lower_optoperand.ail`), reading the type off
  the fallback expression without lowering it.

## Options considered

- **Any fallback expression:** rejected for now. The lowering has no way to type an expression without lowering
  it, and the fallback is lowered in the branch taken on `none`, after the read. Literals and locals cover what
  the probe and the trial drafts wrote (`else 0`, `else ""`, `else -1`, `else v`).
- **Look ahead to the first assignment** (which would also type `if b := best`): rejected in ADR 1198 for the
  same reasons as there: a read would depend on code below it.
- **Help text only:** rejected. The program is clear to a reader and an error here costs an iteration (criterion 1).

## Consequences

- `compiler/check/optpending.ail` (`settle_by_fallback`), one line each in `expr.ail` and `body.ail`;
  `compiler/mir/lower_optoperand.ail` and one line in `lower_err.ail`. Nothing in `lower.ail` (ADR 0823).
- Cases `optional_none_fallback`, and two functions in `optional_none_errors`.
- More programs are accepted; none changes meaning.

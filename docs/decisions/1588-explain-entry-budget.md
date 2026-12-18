# 1588. `ail explain` stops a plain example at a 450-character entry

- **Status:** Accepted
- **Date:** 2026-12-17
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 20 AI semantic API (`ail explain`)
- **Spec rules:** [explain.cover.4](../spec/22-tools.md)
- **Amends:** [ADR 0336](0336-explain-listing-and-length.md), [ADR 1314](1314-explain-text-cut-380.md)

## Context

`explain.cover.4` keeps the mean `ail explain RULE` entry under 400 characters (about 120 tokens). Each batch
of new rules pushed the mean back toward the limit, and the integrator trimmed examples by hand to get under
it. Measured on main de19e3f0 over 2,932 rules: mean 385 characters, median 395, 90th percentile 543,
longest 804. Per entry: header and rule text 275, plain example 93, rejected example 7. Only 123 example
lines in all are over 100 characters, so cutting long lines saves about 1 character an entry.

## Decision

The text form prints a plain example's lines (still at most 4) only while the entry stays within 450
characters; the first line is always printed, and a cut example ends with `  ...` as before. A rejected
program and its repair stay whole (ADR 0336). `--json` is unchanged. The limit of 400 on the mean is
unchanged.

Result over the same 2,932 rules: mean 361 characters (longest 772), a margin of 39 where there were 15.
A new rule can lengthen the mean through its text, which is already cut at 380 characters (ADR 1314),
but no longer through its example.

## Rejected alternatives

- **Cutting example lines over 100 characters.** Saves about 1 character an entry (123 long lines in
  2,932 entries): not durable.
- **Three example lines instead of four.** Mean 357, but it shortens short entries that are nowhere near
  the budget, where a fourth line is cheap and often the line that shows the rule.
- **A budget of 400.** Mean 345, but it drops the second line of most medium entries for a margin the
  450 budget already gives.
- **Raising the 400 limit.** It is the token budget of ADR 0336.

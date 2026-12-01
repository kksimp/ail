# 1443. `to_float` reads a leading `+` and a bare point

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 4 — Types
- **Rules:** amends `type.num.8`. No new syntax
- **Issue:** #1995
- **Amends:** [0130](0130-floats.md) (the `to_float` rules)

## Context

ADR 0130 made `s.to_float()` reject `+1`, `.5`, `-.5` and `1.`, so that every text form of `type.num.7`
reads back and nothing else does. SVG path data, CSS and JSON-adjacent formats write numbers as `.5`,
`-.5` and `+1`; every parser on top of std rewrote the text before calling `to_float` (the Garlic browser
drew a garbled wordmark until it did).

## Decision

`type.num.8` accepts an optional `+` or `-`, then digits, an optional `.` and digits, where the digits
before the `.` or those after it may be missing, not both. `.5`, `-.5`, `+1`, `+.5`, `1.` and `1.e2` read;
`.`, `+`, `-`, `.e1`, `+-1`, `_`, spaces and `+inf` / `+nan` stay `none`. Every text form of `type.num.7` still reads
back. The result is rounded as before. The fast scan (`flt_scan`) and the full path both change.

## Rejected alternatives

- A separate `to_float_lenient`: two parse rules to teach, and every caller must know which one it needs.
  The extra forms are unambiguous, so one rule is simpler for an AI to write against.
- Also accepting `+inf` and `+nan`: no format asks for them, and `type.num.7` never prints them.

## Consequences

`float_parse_grammar`, `strings_to_int_float` and the `os_fmt` golden change on the rows that were `none`. A
program that relied on `+1` or `.5` being `none` as validation now accepts them.

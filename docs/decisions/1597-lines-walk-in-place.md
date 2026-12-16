# 1597. `for line in s.lines()` walks the text in place

- **Status:** Accepted
- **Date:** 2026-12-16
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); beat-C slice S2 (JSON)
- **Topic:** native code generation (ADR 0823 feature files)
- **Spec rules:** none new; keeps [type.str.7, expr.loop.3](../spec/04-types.md)
- **Relates to:** [ADR 1580](1580-str-bytes-in-place.md) (text and bytes in place, PR #2689)

## Context

`for line in text.lines()` built the list of every line before the first turn and held it for the whole loop. On the
S0 benchmark json_small (20 MB of NDJSON, one `parse_json` a line) that list was 393k strings, about 38 MB, and the
program peaked at 91 MB against 22 MB for the C and Rust twins.

## Decision

A `for` over `e.lines()` on a `str`, with a loop variable that is not `mut`, is lowered as a walk
(`compiler/mir/lower_linesfor.ail`, beside `lower_chars_for`): `e` is evaluated once; each turn
`rt.strlines_end` finds the next `\n` from a byte offset (eight bytes at a time, as `str_lines` scans) and
`rt.strlines_piece` makes that line, a `\r` before the `\n` left out (`compiler/rt/native/strlines.ail`). The pieces
are those `lines()` gives. `AIL_OPT_OFF=lineswalk` keeps the list.

## Consequences

- json_small's loop: peak RSS 90 MB to 24.5 MB (cloud x86-64), time unchanged. Any line loop over a large text holds
  one line at a time.
- `tests/cases/lines_walk` checks the pieces (empty, `\n`, `\r\n`, trailing `\r`, multibyte, `break`, `continue`,
  the variable reassigned in the body, nested loops) against the list.
- `xs := s.lines()` and other uses of the list are unchanged.

## Rejected alternatives

- **A lazy `lines()` iterator type.** A surface change, and every other use of `lines()` wants the list.
- **Freeing the list's strings as the loop passes them.** Needs liveness the collector does not have (beat-C S1), and
  the list itself would still be built first.

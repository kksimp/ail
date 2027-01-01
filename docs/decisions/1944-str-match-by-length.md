# 1944. A `match` over texts picks its arm by length first

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076; criterion: speed, output unchanged)
- **Topic:** 23 — Implementation (native optimizer)
- **Spec rules:** native.match.3

## Context

A `match` over a `str` compared the value with each literal in arm order. Keyword tables
(a lexer, a command line, a protocol) have tens of arms, so a word near the end, or no word,
cost tens of calls. 20 million matches over 30 words took 0.80 s against Rust's 0.59 s.

## Options considered

- **Switch on the byte length, then compare the literals of that length (chosen).** One
  length read and a few compares. No new IR, both backends get it (ADR 0008).
- **Compare whole words of the text, as a tree.** Fewer compares still, but more code and a
  second path for long literals. Not worth it until a profile shows the compares.
- **A hash table.** Costs a hash of the value on every match, more than the compares it saves.

## Decision

`compiler/mir/lower_matchtree.ail` takes a `str` match whose arms each test literals (alone or
with `|`), with no guard, at least five distinct literals and more than one length. The first
arm that tests a text takes it, as before. Any other `match` is tested in arm order.
`AIL_OPT_OFF=matchtree` turns it off, as for ADR 0890's integer and enum trees.

## Rationale

Measured on cloud x86-64: 0.80 s to 0.67 s on the program above. Output is that of the
in-order test, which the test case checks with the pass off.

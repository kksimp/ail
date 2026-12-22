# 1673. The formatter fills lists of numbers

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 2 — Core syntax (layout)
- **Spec rules:** none (formatting is non-normative); style rules `fmt.fill`, `fmt.wrap`
- **Amends:** [ADR 0169](0169-canonical-formatting-style.md), point 3
- **Evidence:** kksimp/ail#2866; line counts over this repository (below)

## Context

ADR 0169 splits a list that doesn't fit in 100 characters one element per line. For a codec table (a
quantisation matrix, a Huffman table, window coefficients) that turns 64 numbers into 66 lines. In this
repository about 16,400 lines in 56 files are one number and a comma. An app worked around it by
storing its tables as decimal strings and parsing them at start.

## Decision

`fmt.fill`: when `fmt.wrap` splits a list literal `[...]` whose elements are all number literals, each
with or without a leading `-`, the elements are filled: as many to a line as fit in 100 characters.
Every other list keeps one element per line.

- **Comments.** A statement with a comment inside keeps its line breaks, as before (`fmt.comment`). That
  is how a table keeps rows that carry meaning: a comment in it, on any line but the last.
- **Rows laid out by hand** without a comment did not survive before (they became one number per line)
  and do not survive now (they are filled). A table whose rows matter can also be a list of lists.
- **Nested lists.** The outer list's elements aren't numbers, so each row is its own element on its own
  line, and a row too long for one line is filled.
- **Literal forms.** Decimal, `0x`, `0b` and `0o`, floats and `_` separators are kept as written; numbers
  are never aligned in columns (ADR 0169, point 8).

## Rationale

**Token usage and AI understanding agree.** Each element's own line costs a newline and an indent, about
as much as the number, and a 3,500-line table pushes the code around it out of an AI's context. Nothing
is lost: one number on a line has no more meaning than one of twenty. It stays one canonical layout with
no choice to make. **Readability**: tables read as tables, as in gofmt and rustfmt.

## Consequences

- The files that hold such tables are rewritten once, in the chain that lands this, by
  `tools/fmt/reformat.py`. It checks, without the formatter's help, that only whitespace and trailing
  commas changed, and that a second run changes nothing.
- A change to one number shows a line of about twenty in a diff.

## Rejected alternatives

- *Fill every list of short elements* (names, strings). One name per line gives readable diffs, and names
  carry meaning one by one.
- *Keep the source's rows.* A layout choice again, which ADR 0169 (option B) rejected.
- *Align in columns.* One wider number re-aligns the whole table.

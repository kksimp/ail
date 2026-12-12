# 1565. Format specification `g`: significant digits, shortest of fixed and exponent form

- **Status:** Accepted
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 5 — Strings and formatting
- **Spec rules:** `lex.str.7`, `type.str.11`
- **Amends:** [ADR 0173](0173-format-specifications-in-interpolation.md), [ADR 1087](1087-std-papercuts.md) (the type letters of a specification)

## Context

An application port (a Python generator with `{x:.5g}` and `{x:g}`) found that
`"{0.066667:.5g}"` is `lex.str.7`: a specification had `.N` (fixed decimals)
and the type letters `x`, `b` and `e`, and nothing that picks a notation by the
size of the number. The port had to rebuild C's `%g` by hand from `{x:.4e}`.
Python and C programs use `g` for areas, ids and any value whose size varies.

## Decision

`[.N]g` is added to the specification (`[[fill]align][+][0][width][,][.decimals][x|b|e|g]`).

1. It needs a `float` (`type.str.11`, as `.N` and `e`). `,` does not combine
   with it, as with `e`.
2. `.N` is the number of significant digits. No `.N` means 6, as in C and
   Python; `.0` is 1.
3. The digits are rounded half to even on the value's exact binary value, as C
   and Python do (`{2.675:.3g}` is `2.67`, `{0.15:.1g}` is `0.1`). That is the
   rounding of `.N` and not that of `.Ne`, which cuts the shortest digits.
4. With `X` the decimal exponent of the rounded value: fixed notation when
   `-4 <= X < N`, the exponent form otherwise. The zeros at the end of the
   fraction go, and a `.` left bare goes (`{100.0:g}` is `100`, `{4.0:.4g}` is `4`).
5. `nan` and `inf` print as `{x}` does. Zero is `0` and negative zero `-0`.
6. There is no `G`: the family has no upper-case letter (`E` is not accepted
   either), and `g` writes its exponent letter in lower case.

### Exponent form

The exponent is written as `e` writes it: `e6` and `e-5`, no `+`, no padding to
two digits (`{1234567.0:g}` is `1.23457e6`, where C prints `1.23457e+06`).

## Options considered

- **A — C's exponent (`e+06`, `e-05`) for `g` only (rejected).** Byte-equal with
  C and Python, which the port wanted. But then `{x:e}` and `{x:g}` of one value
  print two exponent styles in the same program, and a reader or a parser of
  program output has to know which letter was written. Consistency inside AIL is
  AI understanding (first in ADR 0076's order); the output text of both reads
  back with `to_float`. A program that must match C writes the padding itself,
  as the port already does for `e`.
- **B — change `e` to C's form too (rejected).** It would change the output of
  every existing `{x:e}` (an ADR 1087 behaviour with goldens) for a cosmetic
  gain, so it is a separate decision; PORT-NOTES gap 2 stays open in
  [OQ-146](../open-questions.md).
- **C — round the shortest digits half up, as `.Ne` does (rejected).** Cheaper
  (no exact arithmetic) but differs from C and Python whenever the shortest
  digits end in a 5 at the cut (`{2.675:.3g}` would be `2.68`), which is common
  in measured data and exactly where a ported program is compared byte for byte.
- **D — a `std.fmt` function instead of a letter (rejected).** Interpolation
  is where formatting is written (ADR 0173); a function would be a second way.

## Consequences

- `compiler/syntax/lex.ail` (grammar, `spec_clash`), `compiler/check/expr.ail`
  (type rule), `compiler/mir/lower_os.ail` (one branch in `fmt_text`) and
  `fmt_gen` in `compiler/rt/native/fmt_spec.ail` (uses `fmt_float_fixed`, which
  rounds exactly, and digit-string rounding above 10^N). Test
  `tests/cases/format_spec_g.ail`.
- The spec, language card, quick reference and `lex.str.7` text carry the letter.

# 1599. `std.app` OpenType features on a text run

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number provisional, to be confirmed by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.43` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 1440](1440-std-app-font-weight-variations-presented.md)

## Context

Native apps turn OpenType features on per run: AppKit's
`monospacedDigitSystemFont` (tabular digits) for line numbers, timers and
tables, small caps, slashed zero, ligatures off in code. A drawn app had no way
to ask, so a column of numbers jiggles where the native app's stays put. The
Lyric Studio port's line-number gutter found it (kksimp/music, lane 4); web
pages need CSS `font-feature-settings` for the same reason.

## Decision

1. `Op.StrFeatures` is `StrStyled` plus `features`, CSS `font-feature-settings`
   text. `Measure.features` carries the same text, so widths agree.
2. The wire op is `Str` with a `features` member (the pattern of ADRs 1421 and
   1440), and a `measure` run carries `features` only when set, so old hosts
   and old goldens are unchanged.
3. Linux hands the text to Pango (HarfBuzz reads CSS syntax); macOS parses it
   into Core Text feature settings by tag; Windows (GDI+) ignores it, as it
   ignores `variations`.

## Rejected alternatives

- **A `tabular` flag.** Covers digits only; small caps, slashed zero and
  ligatures need the same plumbing.
- **A field on `StrStyled`.** Breaks every existing construction (ADR 1421).
- **Features in the `font` text.** `font` is a CSS family list (std.app.28);
  mixing in features makes it ambiguous to read.

## Consequences

Drawn numbers can stay in columns as AppKit's do. On Windows the features are
not drawn until the host moves to a text stack that has them.

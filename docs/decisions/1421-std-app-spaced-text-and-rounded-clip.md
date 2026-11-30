# 1421. `std.app` letter-spacing and rounded clip

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076); number confirmed by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.36`, `std.app.37` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md)

## Context

A browser draws CSS `letter-spacing` text one character at a time, which costs many ops and loses shaping and kerning (kksimp/ail#1916), and fakes `border-radius` clips by painting the corners over, which is wrong over images (kksimp/ail#1915).

## Decision

1. `Op.StrSpaced` is `Str` plus `spacing` in points, added after each grapheme by the host's text layout (Pango `letter_spacing`, Core Text `kCTKernAttributeName`, a per-character advance on Windows).
2. `Op.ClipRound` is `Clip` plus one circular radius per corner (top left, top right, bottom right, bottom left), scaled together when two on one side overlap, as CSS does. `Unclip` ends it.
3. Both travel as the old kind with an extra member (`Str` with `spacing`, `Clip` with `radii`), so a host that does not know them degrades to unspaced text and a rectangular clip, and the clip stack stays balanced.

## Rejected alternatives

- **A `spacing` field on `Str`.** It breaks every existing `Str` construction, Garlic's included.
- **A stateful `Track(spacing)` op.** A text run's look then depends on an op elsewhere, against local reasoning.
- **Elliptical radii and a general path clip.** Corner radii cover `border-radius` for nearly all pages; a path clip is a larger surface on three hosts and can be added as another op.
- **A new wire kind `ClipRound`.** An old host would skip it and the later `Unclip` would pop the wrong clip.

## Consequences

Existing apps compile and draw unchanged. Garlic can replace its per-character text and painted corners. On Windows the spacing is drawn per grapheme at the unspaced advance of the text before it plus the spacing, which keeps kerning but not ligatures, and a rounded clip has hard edges (GDI+ clip regions are not anti-aliased).

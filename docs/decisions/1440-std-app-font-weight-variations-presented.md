# 1440. `std.app` numeric weight, font variations and the `presented` event

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076); number reserved with the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.39`, `std.app.40` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md), [ADR 1421](1421-std-app-spaced-text-and-rounded-clip.md)

## Context

`Op.Str` and `Measure` carry only `bold`, so a variable web font is drawn at the default of every axis and `wght` 400 or 700 (kksimp/ail#1984: a heading 26% wider than in Chromium, and measured and drawn widths disagreeing). A `std.app` program also cannot tell when a frame it sent was drawn, which Garlic needs for time to first paint (kksimp/ail#1976).

## Decision

1. `Op.StrStyled` is `StrSpaced` with an int CSS `weight` in place of `bold`, and `variations` (CSS `font-variation-settings` text). `Measure` gains `weight` (default 0: `bold` decides) and `variations` (default empty), with struct defaults, so existing constructions compile.
2. On the wire the op is `Str` plus `weight` and `variations`, with `bold` set from `weight >= 600`, so an old host draws regular or bold. Linux: Pango weight and `pango_font_description_set_variations`; macOS: the font descriptor's weight and variation attribute; Windows (GDI+) has no weights or axes, so it keeps regular and bold and ignores `variations`, which stays consistent between measure and draw because both use the same call.
3. `EventKind.Presented` with `Event.frame` (the number of the `view` line) and `Event.at` (host monotonic milliseconds), sent by each host after it has drawn a `view` line. Views that arrive before one frame share the event.

## Rejected alternatives

- **New fields on `Op.Str`.** Breaks every existing construction and match, Garlic's included (as ADR 1421).
- **A `stretch` field.** CSS `font-stretch` is `"wdth"` in `variations`; one mechanism.
- **An answer to a request** for `presented`. The host already knows when it draws; a request adds a round trip and a state.
- **A DirectWrite rewrite of the Windows host.** Larger than the ask; a follow-up if Windows needs variable fonts.

## Consequences

Garlic can send the weight and axes a page asks for and measure in the same instance. The macOS and Windows hosts were edited without a build here and need a check on those machines. `presented` on macOS is the completion of a Core Animation transaction after the update, on Windows the end of a synchronous `Update()` paint.

# 1632. `std.kit`: a widget kit drawn on `std.app` canvases

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); Kaleb asked for anything an app builds that other AIL programs would want to go into the standard library (2026-12-19)
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.kit.1-12` ([std-kit.md](../spec/std-kit.md))
- **Builds on:** [ADR 0838](0838-std-app-native-windows.md), [ADR 1629](1629-std-app-cursor-and-tooltip.md), [ADR 1630](1630-std-app-font-features.md), [ADR 1631](1631-std-app-input-methods.md)

## Context

`std.app` gives a window, native nodes and a canvas of drawing ops, but no
widgets drawn on the canvas. Lyric Studio's AIL port (kksimp/music,
`studio/src/ui` and `studio/src/textedit`) built them to match a SwiftUI app
on macOS: buttons, switches, sliders, steppers, segmented controls, pop-ups,
cards, lists, scroll views, menus, sheets, alerts, drags, chips, a text field
and a text editor with input methods. Garlic, ail-edit and ail-llm's chat
draw their own versions of several of these. Every drawn app would otherwise
write them again.

## Decision

1. The kit is `std.kit` (the frame's `Canvas` and `Hit`s, `Ui`, `Act`,
   `Rect`, `Palette`, fonts, text sizes, easing) plus one submodule per family:
   `controls`, `panels`, `icons`, `list`, `scroll`, `menu`, `sheet`, `drag`,
   `chips`, `textedit` (the text model), `field` and `editor`. A std module is
   one file and a method lives in its type's module (`mod.unit.4`), so the
   split follows the types; `Canvas.rect_of` and `Canvas.hit_in` moved into
   the base.
2. Immediate mode with values: a screen redraws a `Canvas` each frame and
   keeps one `Ui`; `Ui.handle(ev, hits)` returns `Act`s. Widgets draw at a
   point and return their frame. Everything is a plain value, so a screen is
   tested by feeding events, with no host.
3. Text widths come from the host (`measure`, std.app.13) and are estimated
   until it answers, the way the studio and Garlic already work.
4. The look is macOS 14's in light and dark; `Ui.accent` defaults to the
   system blue and an app sets its own tint.
5. What was specific to the music app stayed there: the lyric gutter became
   `Editor.set_gutter` and `LineMark`s the app supplies (label, bar, color,
   weight); the style-word helpers of the chips and the title-seeded cover
   gradient stayed in the studio (`cover_thumb` and `empty_hero` take the two
   colors).

## Rejected alternatives

- **One `std.kit` file with everything.** About 5,000 lines in one module
  is hard to read and to load into context; the types split cleanly.
- **Extending `std.ui.widgets`.** That module draws in terminal cells
  (ADR 0314); these widgets draw in points with anti-aliased ops.
- **Retained widgets with callbacks.** Closures held in widget trees make
  state harder to test and to reason about locally; values plus `Act`s keep
  each screen's state in one struct.
- **Native host controls (`std.app` nodes) for everything.** They exist for
  simple forms, but a drawn app needs widgets inside its own canvas, its own
  layout and the same look on every host.

## Consequences

Apps on `std.app` get macOS-style widgets and a text editor with input
methods from the standard library; Lyric Studio switches to them. The look
on Windows and Linux follows the macOS drawings until those hosts get their
own palettes. Icons are the kit's own line drawings of the SF Symbols names
the studio uses; unknown names draw nothing.

# 1598. `std.app` pointer shapes and tooltips over canvas regions

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number provisional, to be confirmed by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.41`, `std.app.42` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md)

## Context

An app that draws its controls on a canvas cannot match the native look: the
pointer stays an arrow over drawn text (a text view shows an I-beam), over
links and splitters, and drawn buttons have no tooltips (SwiftUI's `.help`).
The Lyric Studio port found both while porting its lyrics editor and style
chips (kksimp/music, lane 4).

## Decision

1. `Op.Cursor(x, y, w, h, shape)` names the pointer's shape over a rectangle with
   a CSS `cursor` name. The host maps it to its own cursors (AppKit `NSCursor`,
   GDK named cursors, WinForms `Cursors`) and updates it on pointer motion and
   on a new view, with no round trip to the program.
2. `Op.Tip(x, y, w, h, text)` gives a rectangle a tooltip, shown by the host's
   own tooltip machinery (AppKit tool tip rects, GTK `query-tooltip`, a WinForms
   `ToolTip`).
3. Both draw nothing; the later op wins where rectangles overlap, as later
   drawing covers earlier drawing.

## Rejected alternatives

- **A `cursor(self) str` method on `App`.** One shape for the whole window means
  a program must track the pointer (hover `move` events) and send a new view
  for every boundary it crosses: a round trip per move, and wrong while the
  program is busy.
- **Cursor and tip fields on every drawing op.** Breaks every existing op
  construction (ADR 1421) and ties hit regions to what is drawn.
- **Tooltips drawn by the program.** Needs hover timers and a layer over other
  content, and never looks like the platform's.

## Consequences

Drawn text fields, links, splitters and buttons get native pointers and
tooltips. Old hosts skip both ops (std.app.19), so apps keep working there with
the arrow and no tooltips.

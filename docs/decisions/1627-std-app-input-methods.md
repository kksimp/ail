# 1627. `std.app` input methods for drawn text fields

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number provisional, to be confirmed by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.44` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md)

## Context

The hosts turned each key press straight into a `key` event. A text field drawn
on a canvas (Garlic's omnibox, ail-llm's chat box, Lyric Studio's lyrics
editor) therefore got no Japanese, Chinese or Korean input, no macOS
press-and-hold accents, no emoji picker and no dictation, all of which native
text fields have. Found while porting Lyric Studio's lyrics editor
(kksimp/music, lane 4).

## Decision

1. `Op.Caret(x, y, h)` marks a canvas as a text field and says where its caret
   is. Only such canvases go through the input methods, so games keep raw keys
   and key repeat (press-and-hold would otherwise eat held letters on macOS).
2. Committed text arrives as `key` events, one per grapheme, the events every
   drawn field already handles; no app change is needed beyond the `Caret` op.
3. Composition in progress arrives as a new `compose` event (`EventKind.Compose`)
   so the app draws it at its caret; empty text ends it.
4. Input methods that replace what was just typed (press-and-hold) get one
   `backspace` per replaced grapheme: the host keeps a short buffer of what the
   canvas committed since the caret last moved by a click or a named key, and
   answers the input method's range questions from it.

## Rejected alternatives

- **An `input` event carrying a whole string.** Every existing field would need
  a new handler before typing worked through an input method; per-grapheme
  `key` events work in all of them at once.
- **Always routing keys through input methods.** Breaks games: macOS shows the
  accent popup instead of repeating a held key.
- **The host owning the text (a native text control over the canvas).** Loses
  the drawn look and the app's own layout, the reason for drawing.
- **Full document access for input methods (reconversion, the text around the
  caret).** Needs the app's text on the host side; the short buffer covers
  press-and-hold and composition.

## Consequences

Drawn text fields take every language and the emoji picker. A program that
matches `EventKind` exhaustively must add `Compose`. Reconversion of earlier
text is not supported. Windows input methods draw their own composition
window, so no `compose` arrives there.

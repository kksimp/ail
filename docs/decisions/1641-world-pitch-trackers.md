# 1641. WORLD's DIO and StoneMask pitch trackers in `std.audio.pitch`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library: audio (`std.audio.pitch`, ADR 1622)
- **Spec rules:** std.audio.35, std.audio.36

## Context

Lyric Studio's auto-tune and voice tools use WORLD's voicing and pitch
(pyworld's `dio` and `stonemask`), which differ from YIN's (`yin`,
std.audio.22). The AIL port needs the same frames and F0 values to rounding.

## Decision

`std.audio.pitch` gains `dio(x, channels, rate, f0_floor, f0_ceil, frame_ms)`
with WORLD's defaults and `stonemask(x, channels, rate, t)`, giving WORLD's
results to rounding. StoneMask's frames are independent and run in a `par for`
on all cores. Harvest is left out until something needs it.

## Rejected alternatives

- **YIN alone for singing:** its voicing and F0 differ from WORLD's, so the
  app's results would change.
- **A separate `std.world` module:** the trackers sit beside `yin` in
  `std.audio.pitch`; another module costs an import and a name.
- **Harvest now:** robust but about 10x slower; nothing needs it yet.

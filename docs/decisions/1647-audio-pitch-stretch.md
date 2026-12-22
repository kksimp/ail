# 1647. `std.audio.pitch.stretch`: changing a sound's length, the pitch kept

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number from the designer
- **Topic:** 17 — Standard library
- **Spec rules:** `std.audio.39` ([std-audio.md](../spec/std-audio.md))

## Context

The music app's word editor moves and stretches sung words. It stretched each
piece with FFmpeg's `atempo`, the last FFmpeg call left once the app's audio
files moved to std.audio (Kaleb, 2026-12-19: all of the app in AIL).
`resampler.stretch` (std.audio.21) changes the pitch with the length and
`pitch.shift` (std.audio.22) keeps the length; nothing changed the length alone.

## Decision

1. `pitch.stretch(x, channels, rate, frames)` returns exactly `frames` frames,
   so callers that splice by sample count need no trimming or padding.
2. WSOLA, as `atempo`: 50 ms Hann windows at 50% overlap on the output, each
   taken from within a quarter window of its nominal input place where it
   best continues the previous window (normalised cross-correlation of the
   channel mean, every second sample).
3. It lives in `std.audio.pitch` beside `shift`, the other "pitch versus length"
   function (the designer's placement).

## Consequences

- A 440 Hz tone stays at 440 Hz (to 1%) stretched by 1.3 and squeezed by 0.75,
  at a steady level; word edits sound as they did with `atempo`. Not
  sample-identical to FFmpeg (its search and windows differ).
- Cost: about 30 M multiply-adds per second of 48 kHz audio for the search;
  word pieces are under a second.

## Rejected alternatives

- A phase vocoder: smears transients and makes voices phasey at the small
  ratios word edits use.
- `resampler.stretch`: changes the pitch.
- A new `std.audio.tempo` module: one function, and `pitch` already holds `shift`.

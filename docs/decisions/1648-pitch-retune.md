# 1648. `pitch.retune`: a PSOLA pitch map with the formants kept

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); numbers reserved by the designer; asked for by the music app (Lyric Studio), which the designer wants all AIL
- **Topic:** 17 — Standard library
- **Spec rules:** [std.audio.40](../spec/std-audio.md)
- **Relates to:** ADR 1641 (`dio`, `stonemask`, std.audio.35-36), ADR 1647 (`pitch.stretch`), [ADR 1622](1622-std-audio-sound-toolkit.md) (`pitch.shift`)

## Context

The music app's auto-tune ran the Rubber Band CLI (R3 engine, formants kept) with a pitch
map: a varying shift, a few cents to a few semitones, on a sung vocal. `pitch.shift` moves
everything by one amount and moves the formants with it.

## Decision

`retune(x, channels, rate, t Track, semitones)` (std.audio.40) is pitch-synchronous
overlap-add on the voice's `dio` + `stonemask` track: one grain per period cut at the
cycle's peak and laid down closer together or further apart. Each cycle keeps its shape, so
the formants stay; a map of zeros gives the input back exactly. It stays separate from
`shift` (constant, resampling) and `stretch` (time).

## Consequences

- `tests/cases/std_audio_retune`: identity, a semitone up on a three-harmonic tone (232.8 Hz
  for 233.1), stereo channels moved alike.
- A/B against Rubber Band 3.3 in the app's auto-tune on a real vocal stem (three 20 s
  excerpts): about 4x faster; hard mode 9-12 cents median off-key against Rubber Band's
  21-25; spectral envelope change 1.4 dB against 3.4 dB.
- For one voice: on chords or a mix the grains sound rough.

## Rejected alternatives

- **A phase vocoder with a formant step**: smears consonants and needs an envelope estimate
  per frame; PSOLA keeps each cycle's shape and costs less.
- **Extending `shift` with a map**: `shift` is the app's quick constant shift and its
  results are pinned by tests; a second meaning would change them.

# 1628. An MP3 encoder in `std.audio.mp3`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); Lyric Studio port, lane 14
- **Topic:** standard library, audio files
- **Spec rules:** [std.audio.27-29](../spec/std-audio.md)
- **Relates to:** [ADR 1623](1623-audio-file-writers.md) (WAV and FLAC writers), [ADR 0949](0949-std-audio.md) (std.audio)

## Context

The Lyric Studio app writes MP3 through FFmpeg's libmp3lame: 192 kbit/s for takes and previews, 320 kbit/s
for exports. The port to AIL needs its own encoder; the designer's bar is "identical or better" in quality
and speed. LAME is LGPL and cannot be ported into an Apache-2.0 standard library, so the encoder is written
from the standard (ISO/IEC 11172-3) with tables taken from public-domain sources (PDMP3, minimp3).

## Decision

- `mp3.encode(c, kbps)`: MPEG-1 Layer III, constant bit rate, 32/44.1/48 kHz, mono or joint stereo with
  mid/side chosen per frame. Lower rates (MPEG-2) and variable bit rate are left open; the app uses neither.
- The method (std.audio.29): the standard's filterbank and MDCT with block switching on attacks; a masking
  model per scalefactor band (Bark spreading, tonality from spectral peaks, threshold of hearing, a lower
  threshold below 10 Bark); the outer loop amplifies bands over their allowed noise and, once none is over,
  keeps lowering the worst band's noise while the bits allow (LAME does the same; stopping at "none over"
  cost 0.8 dB of noise-to-mask ratio at 128k and 4 dB at 320k on m3). A frame's bits go first to reaching the masked threshold, shared by
  perceptual entropy, then by coded lines; giving each channel at least the mean starved the mid channel.
- Gapless: an `Info` frame (frame count, bytes, seek table) and an ID3v2.3 `iTunSMPB` comment with the
  1057-sample delay and the padding. FFmpeg 6 trims only LAME tags whose version string names LAME or
  FFmpeg, so it plays our files with the delay; we do not write another encoder's name.
- Work runs on all cores in chunks of 256 granules (memory stays small on long clips); the bit budgets and
  frame layout are sequential, so the bytes do not depend on the core count.

## Consequences

Noise-to-mask ratio (lower is better; an FFT ear model over 2048-sample frames, averaged over bands and
frames, and the share of frames with any band above its mask), four 25 s to 133 s songs, 44.1 kHz stereo:

| song | ours 128k | LAME 128k | ours 320k | LAME 320k |
|---|---|---|---|---|
| m1 (133 s) | -9.90 dB, 24.5% | -8.90 dB, 37.0% | -25.71 dB | -24.17 dB |
| m2 | -13.35 dB, 5.3% | -10.80 dB, 22.3% | -28.86 dB | -24.95 dB |
| m3 | -9.51 dB, 21.7% | -8.95 dB, 29.6% | -23.52 dB | -21.36 dB |
| m4 | -13.32 dB, 12.0% | -13.38 dB, 9.4% | -30.03 dB | -28.63 dB |

- Every file decodes in FFmpeg without errors and with the expected 1057-sample lag. This is a measured
  model, not a listening test; the designer's A/B by ear on the Mac is the final check.
- Speed, wall time including reading and writing the files (cloud x86-64, 4 cores):

| | 25 s, 128k | 25 s, 320k | 133 s, 128k | 133 s, 320k |
|---|---|---|---|---|
| `std.audio.mp3` | 0.34 s | 0.39 s | 1.60 s | 1.71 s |
| FFmpeg 6.1 libmp3lame (what the app runs) | 0.52 s | 0.50 s | 2.49 s | 2.44 s |
| LAME 3.100 | 0.35 s | 0.38 s | 1.87 s | 1.90 s |

  On one core ours takes 0.75 s for the 25 s song, about twice LAME; the margin comes from the cores.
- Tests: `tests/cases/std_audio_mp3` (layout, frame walk, tag, errors).

## Rejected alternatives

- **Porting LAME or using its library.** LGPL; not compatible with the standard library's licence, and
  linking a C encoder breaks custom tooling by default (ADR 0009).
- **A LAME tag with "LAME" or "Lavc" as the encoder** so FFmpeg trims the delay: it would claim another
  encoder made the file.
- **Tonality from the flatness of the MDCT lines.** A band of noise measures as half tonal, so the model
  protected noisy high bands too much; peaks of the pseudo-spectrum (the line and its neighbours' slope) do
  not have that bias.
- **Stopping the outer loop when no band is over its allowed noise** (ISO's description): 0.8 dB (128k) to
  4 dB (320k) worse noise-to-mask on m3.

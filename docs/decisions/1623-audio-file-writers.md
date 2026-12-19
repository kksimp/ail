# 1623. WAV and FLAC writers in `std.audio.wav` and `std.audio.flac`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); Lyric Studio port, lane 14
- **Topic:** standard library, audio files
- **Spec rules:** [std.audio.7 (widened), std.audio.23-26](../spec/std-audio.md)
- **Relates to:** [ADR 0949](0949-std-audio.md) (std.audio), [ADR 0974](0974-flac-decoding.md) (FLAC decoding)

## Context

The Lyric Studio port to AIL must write what the app writes today through FFmpeg: 16-bit WAV for previews,
24-bit WAV for the streaming master and voice clips, 32-bit integer WAV for intermediate steps, FLAC of 16
or 24 bits for releases, and MP3. `std.audio` had a 16-bit WAV writer and reader and a FLAC decoder only.
The designer's bar is "identical or better": files as good as FFmpeg's, made at least as fast.

## Decision

- `std.audio.wav.encode(c, Kind)` writes `Int16`, `Int24`, `Int32` and `Float32` in FFmpeg's layout
  (extensible format chunk past 16 bits, two channels or 48 kHz; FFmpeg's default speaker masks; a `fact`
  chunk for float), so files are byte-identical to `ffmpeg -bitexact` for samples on the grid. Integers
  round to nearest (ties to even); FFmpeg truncates float to 24 bits, so ours are within half a step instead
  of one. `encode16_dither` adds high-passed triangular dither (the app's 16-bit release uses FFmpeg's
  `triangular_hp`) from a seeded generator, so a file is reproducible.
- `audio.decode_wav` reads every kind back: 8 to 32-bit integers and 32 or 64-bit float, plain or extensible.
  One reader, in `std.audio`, for both the player and the tools.
- `std.audio.flac.encode(c, bits)` (8 to 24 bits) works as FFmpeg's default level: 4096-sample frames, best of
  constant, verbatim, fixed and LPC order 1-8 from Welch-windowed autocorrelation with 15-bit coefficients,
  wasted-bit removal, partitioned Rice codes, stereo mode by order-2 residual sums, MD5 in STREAMINFO. Frames
  are encoded with a parallel map, so every core works and the bytes do not depend on the core count.

## Consequences

Measured in the cloud container (x86-64, 4 cores), 205 s of 44.1 kHz stereo music, 16-bit:

| | size | time |
|---|---|---|
| `std.audio.flac` | 17,779,100 | 0.73 s |
| FFmpeg 6.1 `flac` (what the app runs) | 17,842,643 | 0.80 s |
| libFLAC 1.4 `-5` | 17,726,675 | 0.37 s |

- Every test file passes `flac -t` (CRCs and MD5) and decodes to the same integers in FFmpeg; 52 WAV format
  and channel cases match FFmpeg byte for byte; WAV writing runs at FFmpeg's speed.
- On one core the FLAC encoder is about three times slower than libFLAC; half of the single-core time is the
  runtime's MD5 (`rt.hash_md5_block`, about 120 MB/s), which a faster MD5 would remove.
- Tests: `tests/cases/std_audio_wav`, `tests/cases/std_audio_flac_encode`.

## Rejected alternatives

- **libFLAC's Tukey(0.5) window.** On music with little energy above 16 kHz (most lossy-sourced and
  band-limited material) its leakage hides the high-frequency floor, LPC loses to the fixed predictors, and
  files are 3 to 10% larger than with Welch, which FFmpeg uses.
- **Planning all four stereo modes in full** (libFLAC `-m`). 0.2% smaller on the test songs for twice the
  subframe work.
- **Byte-identical FLAC to FFmpeg.** FFmpeg's bytes depend on its version and options; lossless output,
  `flac -t` and size are what matter.
- **A free-form WAV format struct.** Four kinds cover what the app and the stores take, and a closed enum
  leaves no invalid combination.

# 1695. Readers for Ogg, AIFF and Apple Lossless files

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); from the Lyric Studio app
- **Topic:** standard library, audio files
- **Spec rules:** [std.audio.42 to 44](../spec/std-audio.md)
- **Relates to:** [ADR 0990](0990-std-audio-opus.md) (Opus), [ADR 1646](1646-aac-decoder-mp4-reader-tags.md) (AAC, MP4 reader)

## Context

Lyric Studio measures songs its user picks. Its file picker offers AIFF and OGG, and an M4A can hold Apple
Lossless; `std.audio` read none of them. `std.audio.opus` decodes packets but nothing took them out of a file.

## Decision

- Four modules: `std.audio.ogg` (pages, tags, trimming, and which decoder), `std.audio.vorbis`,
  `std.audio.aiff`, `std.audio.alac`. The names a caller needs are `ogg.decode`, `aiff.decode` and
  `alac.decode_m4a`, each `Clip ! AudioError` as the other readers.
- Vorbis packets and ALAC packets are independent (but for Vorbis's overlap), so runs of 32 decode on every core.
- An Opus packet the decoder refuses (a mode change with no redundant frame) is tried once with a new
  decoder, then is silence, so the sound after it stays in time.
- `decode_flac` returns an error for a damaged frame (predictor shift, partitions, subframe width, sample
  range, channel assignment), which could trap.

## Sources (ADR 0510)

- Ogg, AIFF: written from RFC 3533, RFC 7845 and Apple's AIFF-C description.
- Vorbis: written from the Xiph.Org Vorbis I specification (public domain); codeword assignment works as in
  stb_vorbis (public domain). No libvorbis or FFmpeg code.
- ALAC: a port of Apple's reference decoder, Apache-2.0, named in `NOTICE`.

## Consequences

Largest difference a sample against FFmpeg 6.1 on 20 s of made-up music (chords, clicks, noise, silence):

| Files | Against | Difference |
|---|---|---|
| Vorbis, quality 0 to 10, 8 to 48 kHz, mono, stereo, 5.1 | FFmpeg `vorbis` | 4e-7 |
| Vorbis from FFmpeg's own encoder | libvorbis | same length, 16-bit rounding and clipping (FFmpeg's decoder differs from both by up to 0.3) |
| Opus, CELT, hybrid, SILK, DTX, 20 and 60 ms | libopus | 16-bit rounding and clipping |
| FLAC in Ogg; AIFF at 8, 16, 24, 32 bits, `sowt`, floats, G.711; ALAC at 16 and 24 bits | FFmpeg | 0 |

- FFmpeg drops 128 samples at the end of some short or joined Vorbis files; this keeps what the pages say.
- Speed, 200 s of 44.1 kHz stereo, cloud x86-64 with 4 cores: Vorbis 0.74 s, Opus at 128 kb/s 3.7 s (one core).
- 1,300 damaged files (cut, changed bytes, missing bytes): an error or the rest of the sound, no trap once `decode_flac` had those checks.
- Tests: `tests/cases/std_audio_ogg`, files in `tests/data/ogg`, `aiff` and `alac`.

## Rejected alternatives

- **Vorbis floor type 0.** Only encoders from before 2002 wrote it and none is left to test with; the error names it.
- **Opus above two channels.** It needs several decoders and self-delimited packets; no file has asked for it.
- **Decoding inside `std.audio`.** `decode_flac` is there, but every program using `std.audio` would build the decoders.

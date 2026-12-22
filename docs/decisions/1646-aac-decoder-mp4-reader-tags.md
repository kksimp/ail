# 1646. An AAC-LC decoder, an MP4 reader and tag reading

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); Lyric Studio port (ffmpeg removal); number assigned by the designer
- **Topic:** standard library, audio files
- **Spec rules:** [std.audio.38](../spec/std-audio.md)
- **Relates to:** [ADR 1624](1624-std-h264-mp4-aac-writers.md) (AAC encoder, MP4 writer), [ADR 1645](1645-mp3-decoder.md) (MP3 decoder)

## Context

The Lyric Studio app reads M4A and AAC files and the tags of its songs (title, artist, cover, lyrics) through
FFmpeg and ffprobe. The designer wants the app in AIL with no FFmpeg. `std.audio.aac` only encodes and
`std.media.mp4` only writes. FFmpeg and FAAD2 are LGPL/GPL and cannot be ported into the Apache-2.0
standard library.

## Decision

- `aac.decode_m4a(b)` and `aac.decode_adts(b)`, both `Clip ! AudioError`, beside the encoder: AAC-LC, mono
  or stereo, 8-96 kHz, long and short windows, sine and KBD shapes, mid/side and intensity stereo, noise
  substitution, pulse data and TNS. HE-AAC, LTP, main, SSR and more than two channels are an error: the
  app's files are AAC-LC stereo. Written from the standard's syntax (ISO/IEC 14496-3); the Huffman codebooks
  and band tables are the encoder's (VisualOn, Apache-2.0). The inverse MDCT runs through the encoder's FFT
  (N/4-point complex).
- Gapless: in an M4A the first edit skips its start and keeps its duration (FFmpeg skips but keeps the whole
  last frame); without an edit list an `iTunSMPB` tag does. ADTS keeps every sample, as FFmpeg.
- Noise substitution uses a fixed generator: the noise has FFmpeg's band energy but not its samples, so
  output stays the same on every run and host.
- Speed: frames are independent except for the overlap, so runs of 32 frames decode on every core, each run
  decoding one frame early to rebuild the overlap exactly.
- `mp4.read(b) Movie ! ReadError` in `std.media.mp4`: tracks with handler, sample entry, timescales, audio
  rate, channels, esds object type and decoder configuration (or avcC), every sample's offset and size, and
  the first edit. Fragmented files are an error.
- A new module `std.audio.tags`: `read`, `id3`, `mp4` give a `Tags` (title, artist, album, album artist,
  genre, year, track, comment, lyrics, cover, and every text field by key). ID3v2.2-2.4 and ID3v1, ISO-8859-1,
  UTF-16 and UTF-8, unsynchronisation; iTunes `ilst` items. FFmpeg writes an MP3's comment and lyrics as
  `TXXX` frames, so those fill `comment` and `lyrics` when no `COMM`/`USLT` frame does. Reading never fails;
  a broken tag gives empty fields. Tags get their own module because MP3 and M4A both have them.

## Consequences

- Against FFmpeg 6.1's `aac` decoder, largest difference per sample: FFmpeg-encoded stereo at 44.1 kHz with
  mid/side, intensity stereo, TNS and short windows; mono 22.05 kHz; 8 and 48 kHz; ADTS; files from our own
  encoder: at most 3e-7, equal length except the M4A end (FFmpeg outputs the rest of the last frame).
  Noise-substituted bands are within 0.1 dB of FFmpeg's energy.
- Speed, 180 s 44.1 kHz stereo 192k M4A, cloud x86-64 4 cores: 0.52 s; `ffmpeg -i f.m4a -f f32le
  /dev/null` 0.64 s.
- Tags: ffmpeg-written MP3 (ID3v2.3 and 2.4, JPEG cover) and M4A (PNG cover) files read field for field.
- Tests: `tests/cases/std_audio_aac_decode` (files in `tests/data/aac`, tagged MP3s in `tests/data/mp3`, our
  encoder and writer round trip, ID3v1, errors).
- Our writer's movie timescale is 1000, so an encoder round trip keeps the length to the millisecond only.

## Rejected alternatives

- **Porting FFmpeg's or FAAD2's decoder.** LGPL and GPL.
- **FFmpeg's noise generator.** It would make noise sample-identical to one decoder only; the standard leaves
  it to the decoder.
- **Tags inside `std.audio.mp3` and `std.audio.aac`.** ID3 also appears before ADTS streams and in WAV; one
  module keeps one `Tags` type.
- **A direct O(N^2) inverse MDCT.** Four times slower than the FFT for long blocks.

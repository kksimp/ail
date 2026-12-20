# 1645. An MP3 decoder in `std.audio.mp3`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); Lyric Studio port (ffmpeg removal); number assigned by the designer
- **Topic:** standard library, audio files
- **Spec rules:** [std.audio.37](../spec/std-audio.md)
- **Relates to:** [ADR 1628](1628-mp3-encoder.md) (MP3 encoder), [ADR 0949](0949-std-audio.md) (std.audio)

## Context

The Lyric Studio app reads MP3 (its own takes, imported songs) through FFmpeg. The designer wants every
line of the app in AIL with no FFmpeg, so `std.audio` needs a decoder that gives the same samples. FFmpeg's
decoder is LGPL and cannot be ported into the Apache-2.0 standard library; minimp3 is CC0.

## Decision

- `mp3.decode(b) Clip ! AudioError` beside `encode` in `std.audio.mp3`: Layer III of MPEG-1, 2 and 2.5,
  every sample rate, mono/stereo with mid/side and intensity stereo, long/short/mixed blocks, CBR, VBR and
  free format. Layers I and II are left out: no file the app meets uses them.
- Bitstream reading, scalefactor layout and stereo processing follow minimp3 (CC0); the Huffman tables are
  the encoder's (ADR 1628), turned into trees with an 8-bit first lookup. The inverse MDCT and synthesis are
  the standard's formulas in double precision, the synthesis matrixing through minimp3's fast 32-point DCT.
- Gapless as FFmpeg: a LAME tag trims delay + 529 and the padding; otherwise `iTunSMPB` (what our encoder
  writes, so `decode(encode(c))` lines up with `c` sample for sample).
- Cut streams as FFmpeg: granules whose reservoir lies before the first frame are silence; a cut last frame
  is decoded with zeros.
- Speed: the Huffman decoding is sequential (the bit reservoir), so it fills the spectra of all granules
  first; the inverse MDCT and synthesis then run on every core in runs of 48 granules, each run starting two
  granules early so its state is exactly a sequential run's. The output does not depend on the core count.

## Consequences

- Against FFmpeg 6.1's float decoder (`mp3float`), largest difference per sample (float32 rounding):
  LAME CBR/VBR at 32/44.1/48 kHz, MPEG-2 (16-24 kHz), MPEG-2.5 (8-12 kHz), mono and joint stereo, short
  blocks, libshine: at most 2.1e-6 (SNR 114-126 dB); ISO conformance streams `si`, `si_block` (mixed
  blocks), `si_huff`, `sin1k0db` (cut start), `compl` (cut end), `hecommon`: at most 8.6e-6. Lengths are
  equal on all. `he_free` (free format), which FFmpeg refuses, matches minimp3 to 1.3e-7. `he_mode`
  (mode changes) differs only by our 0.5 stereo-to-mono mix where FFmpeg's resampler uses 1/sqrt 2; its
  joint stereo run (intensity and mid/side, all four mode extensions) cut out as a stereo file matches to
  1.9e-7.
- Speed, 180 s 44.1 kHz stereo 192k, cloud x86-64 4 cores: 0.64-0.70 s decode; `ffmpeg -i f.mp3 -f f32le
  /dev/null` 0.60 s wall.
- Tests: `tests/cases/std_audio_mp3_decode` (three LAME files in `tests/data/mp3`, an encode round trip,
  a tag before the audio, a cut file, errors).

## Rejected alternatives

- **Porting FFmpeg's decoder.** LGPL.
- **Bit-by-bit Huffman decoding.** It cost a third of the decode time; the 8-bit lookup reads most codes in
  one step.
- **The standard's 64x32 synthesis matrix.** Half of it is a mirror; the fast DCT cut the filterbank time
  by more than half.
- **Silence for a whole frame with a missing reservoir.** FFmpeg decodes the granules whose bits are there;
  doing the same keeps cut files equal to FFmpeg's output.

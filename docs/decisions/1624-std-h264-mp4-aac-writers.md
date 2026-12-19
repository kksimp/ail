# 1624. `std.video.h264`, `std.media.mp4`, `std.audio.aac`: an H.264 + AAC MP4 writer in AIL

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; media
- **Spec rules:** `std.h264.1`-`std.h264.6` ([std-h264.md](../spec/std-h264.md)), `std.mp4.1`-`std.mp4.4` ([std-mp4.md](../spec/std-mp4.md)), `std.aac.1`-`std.aac.4` ([std-aac.md](../spec/std-aac.md))
- **Builds on:** [ADR 0989](0989-std-video-vp9.md), [ADR 0009](0009-custom-tooling-policy.md), [ADR 0010](0010-no-llvm-backend.md), [ADR 0510](0510-licence-apache-2-with-runtime-exception.md)
- **Requested by:** the designer, for the AIL port of Lyric Studio: its TikTok clip export (1080x1920, 30 fps, H.264 High at x264 CRF 18 with an 8 Mbit/s cap, AAC 192k, fast start) must look and perform the same or better without ffmpeg (2026-12-19).

## Context

The app exports clips by piping frames to ffmpeg (libx264 preset medium, CRF 18, maxrate 8M, bufsize 12M; AAC 192k). AIL can decode VP9 and Opus but has no video or audio encoder and no MP4 writer, and ADR 0010 rules out linking one.

## Decision

Three standard modules written in AIL:

- `std.video.h264` encodes I420 frames to an H.264 High profile Annex B stream, written from Rec. ITU-T H.264 (02/2016): CABAC; intra 4x4 and 16x16; P and B pictures with 16x16 partitions, skip and spatial direct, quarter-sample motion; three B pictures between anchors as a pyramid (the middle one a reference, implicit weighted bi-prediction, an MMCO that keeps the anchors in a 3-frame DPB); deblocking; per-macroblock QP from adaptive quantisation (log variance against the frame mean); B pictures at +3 (pyramid reference) and +5 QP; a VBV model that raises QP as the buffer drains. Pictures are cut into slices of macroblock rows that are coded with `par`, and the non-reference B pictures of a group are coded together. Each slice has deblocking idc 2 (no filtering across slice edges), so slices are independent. The stream decodes bit for bit like ffmpeg's decoder (checked on every change: intra, P, B, multi-slice, AQ, odd sizes).
- `std.media.mp4` writes ISO base media files: one avc1 track (avcC from the stream's SPS and PPS, a BT.709 `colr` box, `ctts` and an edit list for the B-frame delay, `stss`) and one mp4a track (esds with the AudioSpecificConfig, an edit list for the encoder delay), samples in one-second interleaved chunks, `moov` before `mdat` (fast start).
- `std.audio.aac` encodes AAC-LC: sine-window MDCT (long and eight-short blocks with transient detection), M/S by band, thresholds from band energy, flatness and a low-band bias with spreading and the threshold in quiet, scale factors from a noise estimate, and a rate loop over a global offset with a bit reservoir.

The CABAC initialisation table comes from OpenH264 (BSD-2-Clause) and the AAC Huffman codebooks and band tables from the VisualOn AAC encoder (Apache-2.0), both through generator scripts in `tools/media/` and credited in NOTICE. No code from x264 or ffmpeg (GPL/LGPL) was used.

Measured in the cloud (4 cores) on a synthetic 1080x1920 lyric clip with a slow zoom over a noisy night-city background and a fade-in: at QP 17.7 the stream has the PSNR of x264 medium CRF 18 and SSIM within 0.0007 at about 10% more bytes; coding speed is about 13 frames a second against x264's 35. AAC at 192k has the overall SNR of ffmpeg's AAC encoder on a synthetic music test.

## Rejected alternatives

- **Linking libx264/ffmpeg or VideoToolbox.** ADR 0010 and ADR 0009; x264 is GPL, which ADR 0510 does not allow.
- **Constant QP without AQ or B pictures.** 30-50% more bytes than x264 for the same quality.
- **Rate control by re-encoding pictures over the VBV limit.** Costly; the export's average rate (about 5 Mbit/s) is well under the 8 Mbit/s cap, so a QP rise ahead of trouble is enough.
- **Deblocking across slice edges.** Would make slices depend on each other and serialise the filter.
- **ADTS AAC.** MP4 carries raw access units; the decoder configuration goes in esds.

## Consequences

Speed is the gap: the hot loops (SATD, motion compensation, half-sample filter, transforms) run as scalar AIL at about five times the instructions of C; SIMD kernels for them are the next step (a follow-up PR). Not yet: 8x8 transform and smaller partitions, multiple reference frames for P, weighted prediction for fades, trellis and RD mode decision, scene-cut detection, interlace, 4:2:2/10-bit; AAC has no TNS or PNS.

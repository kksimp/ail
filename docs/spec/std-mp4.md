# Standard library: `std.media.mp4` MP4 writing

Chapter key: `std`

> **Status:** Draft (ADR 1624). Written in AIL in `std/media/mp4.ail` and
> tested by `tests/cases/std_media_mp4.ail`.

**std.mp4.1** — `use std.media.mp4` imports a standard module written in AIL
that writes MP4 files (ISO/IEC 14496-12 and 14496-15). `mp4.writer(width,
height, fps)` makes a `Writer` for one H.264 track of that display size and
frame rate.

**std.mp4.2** — `w.add_video(annexb, index, key)` adds one coded picture in
decoding order: its NAL units in Annex B form (as `std.video.h264` gives them),
its frame number in display order and whether it is a sync picture. SPS and
PPS NAL units go to the track's sample description; the others become the
sample, each after its length in four bytes.

**std.mp4.3** — `w.set_audio(rate, channels, bitrate)` adds an AAC-LC track;
`w.add_audio(au)` adds one raw access unit of 1024 samples a channel (as
`std.audio.aac` gives them). `w.audio_delay` is the number of samples the
encoder put before the signal and `w.audio_length` the samples a channel of
real audio (0: all of them); edit lists hide the rest.

**std.mp4.4** — `w.finish() List[u8]` is the file: `ftyp`, then `moov` (so
playback can start before the whole file arrives), then `mdat` with the
samples in chunks of about one second, video and audio alternating. Display
times start at 0: the B-frame reorder delay goes in `ctts` and an edit list. The
movie timescale is the audio's sample rate (the video's timescale when there is
no audio), so the audio's edit list ends on its last real sample.

## Rejected alternatives

- `moov` at the end, then moved: the whole index is known before writing, so it
  is written first.
- Fragmented MP4: one file for upload needs no fragments, and some editors
  handle them badly.

## Examples

```ail rules=std.mp4.1,std.mp4.2,std.mp4.3,std.mp4.4
use std.media.mp4

fn main()
    mut w := mp4.writer(16, 16, 30)
    w.add_video([0, 0, 0, 1, 103, 100, 0, 30, 0, 0, 0, 1, 104, 238, 0, 0, 0, 1, 101, 136], 0, true)
    f := w.finish()
    print("{f.len()} bytes")
```

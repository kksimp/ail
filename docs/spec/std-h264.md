# Standard library: `std.video.h264` H.264 encoding

Chapter key: `std`

> **Status:** Draft (ADR 1624). Written in AIL in `std/video/h264.ail` and
> tested by `tests/cases/std_video_h264.ail`.

**std.h264.1** — `use std.video.h264` imports a standard module written in AIL
that encodes I420 frames as an H.264 stream (Rec. ITU-T H.264, High profile,
4:2:0, 8-bit, progressive) in Annex B form: NAL units after start codes.
`h264.encoder(width, height, fps)` makes an `Encoder` for frames of that size
(even numbers); the stream is coded in whole macroblocks (`e.w`, `e.h`, the
size rounded up to 16) and cropped back to `width` x `height`.

**std.h264.2** — `e.encode(y, u, v) List[Coded]` takes the next frame's planes
without padding (`y` is `width * height` bytes, `u` and `v` `width / 2 *
height / 2`), rows top to bottom. It returns the pictures now coded, in
decoding order, which differs from display order when B pictures wait for the
next anchor: often none, sometimes several. `e.flush() List[Coded]` codes the
frames still waiting; call it after the last frame. Every frame given comes
back exactly once.

**std.h264.3** — A `Coded` has `data` (the picture's NAL units; an IDR picture
starts with the SPS and PPS), `index` (its frame number in display order,
from 0), `key` (an IDR picture, where decoding can start) and the decoder's
reconstruction `rec_y`, `rec_u`, `rec_v` (`e.w` x `e.h` and half that).

**std.h264.4** — Settings are fields, set before the first frame: `qp` (a
`float`, the QP of I and P pictures, lower is better; default 17.7), `bframes`
(0-3 B pictures between anchors; default 3), `keyint` (frames between IDR
pictures; default 250), `slices` (bands of macroblock rows coded in parallel;
default 8), `aq` (adaptive quantisation strength in hundredths; default 40, 0
turns it off), `boff_ref` and `boff` (the QP offsets of the middle, reference B
picture and of the others; defaults 3 and 5), and `maxrate` and `bufsize`
(bits a second and buffer bits of a VBV cap; 0 turns it off).

**std.h264.5** — The stream follows Rec. ITU-T H.264: any conforming decoder
gives `rec_y`, `rec_u` and `rec_v` for each picture. The SPS signals BT.709
colour in studio range, square pixels and the frame rate.

**std.h264.6** — The output is a function of the frames and the settings
alone: the same input gives the same bytes on every target and with any
number of cores.

## Rejected alternatives

- A rate (bits a second) as the main setting: a quality level keeps easy and
  hard clips at the same look; the VBV cap bounds the peaks.
- Returning one picture per frame in display order: B pictures need later
  frames first, and a muxer wants decoding order.
- Frames with padding or strides: callers have plain I420 planes.

## Examples

```ail rules=std.h264.1,std.h264.2,std.h264.3,std.h264.4,std.h264.5,std.h264.6
use std.video.h264

fn main()
    mut e := h264.encoder(32, 32, 30)
    e.bframes = 0
    y := bytes.from_list([(i % 32 * 8).to_u8() for i in 0..1024])
    uv := bytes.from_list([128.to_u8() for _ in 0..256])
    for c in e.encode(y, uv, uv)
        print("{c.index} {c.key} {c.data[4] & 31}")   # 0 true 7 (the SPS comes first)
```

# Standard library: `std.audio.aac` AAC encoding

Chapter key: `std`

> **Status:** Draft (ADR 1624). Written in AIL in `std/audio/aac.ail` and
> tested by `tests/cases/std_audio_aac.ail`.

**std.aac.1** — `use std.audio.aac` imports a standard module written in AIL
that encodes AAC-LC (ISO/IEC 14496-3). `aac.encoder(rate, channels, bitrate)`
makes an `Encoder` for 44100 or 48000 Hz, one or two channels, at about
`bitrate` bits a second.

**std.aac.2** — `e.encode(samples) List[List[u8]]` takes interleaved samples
in -1.0..1.0 (as a `std.audio` clip holds them) and returns the access units
now complete: raw `raw_data_block`s of 1024 samples a channel, no ADTS
header. `e.flush()` returns the rest after the input ends, padded with
silence.

**std.aac.3** — `e.delay()` is the number of samples a channel (1024) the
decoder outputs before the first input sample; an MP4 edit list skips them
(`std.mp4.3`).

**std.aac.4** — Each access unit uses at most its share of the bit rate plus
what earlier units left unused, within the decoder's buffer (6144 bits a
channel); the average rate is `bitrate` or less.

## Rejected alternatives

- ADTS output: MP4 needs the raw units, and ADTS adds 7 bytes a unit.
- Long windows only: attacks (drums) spread pre-echo over 46 ms; eight short
  windows keep it within 6 ms.

## Examples

```ail rules=std.aac.1,std.aac.2,std.aac.3,std.aac.4
use std.audio.aac

fn main()
    mut e := aac.encoder(44100, 2, 192000)
    mut units := e.encode([0.0 for _ in 0..8820])
    units.extend(e.flush())
    print("{units.len()} units, delay {e.delay()}")
```

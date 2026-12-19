# Standard library: `std.audio` sound

Chapter key: `std`

> **Status:** Draft (ADR 0949). Part 1 (clips,
> mixing, WAV) is written in AIL in `std/audio/audio.ail` and tested by
> `tests/cases/std_audio.ail`; the file writers are `std/audio/wav.ail` and
> `std/audio/flac.ail` (tests `std_audio_wav`, `std_audio_flac_encode`). Part 2 (devices) is built for macOS.

**std.audio.1** — `use std.audio` imports a standard module written in AIL.
A `Clip` has `rate` (Hz), `channels` and `samples`: interleaved floats in
`-1.0..1.0`. Sound is plain data, so an agent can build, inspect and test it
without a device.

**std.audio.2** — `frames(c)` is `samples.len() / channels`; `duration_ms(c)`
is `frames * 1000 / rate`.

**std.audio.3** — `silence(rate, channels, ms)` and `tone(freq, ms, rate, amp)`
(mono sine) make clips.

**std.audio.4** — `gain(c, g)` scales; `peak(c)` is the largest absolute sample.

**std.audio.5** — `concat(a, b)` and `mix(a, b)` need equal rate and channels,
else `AudioError`. `mix` sums, clamps to `-1.0..1.0`, and lasts as long as the longer clip.

**std.audio.6** — `to_mono(c)` averages channels; `resample(c, rate)` is linear.

**std.audio.7** — `decode_wav(b bytes) Clip ! AudioError` reads RIFF/WAVE
integer PCM of 8, 16, 24 or 32 bits and IEEE float of 32 or 64 bits, with a
plain or a `WAVE_FORMAT_EXTENSIBLE` format chunk; other chunks are skipped.
An integer is divided by 2^(bits-1) (8-bit is unsigned around 128).
`encode_wav(c) bytes` writes 16-bit PCM, clamping; `std.audio.wav` writes the
other kinds (std.audio.23). *(ADR 1623)*

**std.audio.8** — `to_pcm16(c) bytes` is the clip as raw little-endian 16-bit
PCM, interleaved, clamped; `from_pcm16(b, rate, channels) Clip` is the reverse.

**std.audio.11** — `decode_flac(b bytes) Clip ! AudioError` reads a FLAC file
of 8 to 24 bits per sample: constant, verbatim, fixed and LPC subframes,
rice residuals, and the stereo modes (left/side, side/right, mid/side). The
CRCs and the MD5 are not checked. Other data fails with `AudioError`. *(ADR 0974)*

## Files

**std.audio.23** — `use std.audio.wav`. `encode(c Clip, k Kind) bytes` writes
a WAV file of `enum Kind` `Int16`, `Int24`, `Int32` or `Float32` (`bits(k)` is
16, 24, 32, 32). An integer sample is `c` times 2^(bits-1), rounded to the
nearest integer (ties to even) and clamped to the kind's range; a `Float32`
sample is the `f32` nearest `c`, unclamped. The layout is FFmpeg's: a 16-byte
`fmt ` chunk for 16-bit PCM of at most two channels and 48 kHz, otherwise
`WAVE_FORMAT_EXTENSIBLE` with FFmpeg's default speaker mask for 1 to 8
channels (0 above), a `fact` chunk for float, and a pad byte after odd data.
So a file is byte for byte the one `ffmpeg -c:a pcm_s16le|pcm_s24le|pcm_s32le|pcm_f32le
-bitexact` writes from the same samples on the grid. *(ADR 1623)*

**std.audio.24** — `encode16_dither(c, seed int) bytes` is `encode(c, Int16)`
with high-passed triangular dither added before rounding: per channel, the
difference of two successive uniform values in -0.5..0.5 steps from a 31-bit
linear congruential generator started at `seed`, so a seed always gives the
same file. *(ADR 1623)*

**std.audio.25** — `use std.audio.flac`. `encode(c Clip, bits int) bytes ! AudioError`
writes a FLAC file of 8 to 24 bits per sample, 1 to 8 channels and rates up
to 655350 Hz; anything else is an `AudioError`. Samples are quantized as
std.audio.23 does. The stream is STREAMINFO (with the MD5 of the samples) and
frames of 4096 samples (the last shorter), each with its CRC-8 and CRC-16.
`decode_flac` (std.audio.11) and every FLAC decoder read it back to the same
integers. *(ADR 1623)*

**std.audio.26** — The encoder's choices match libFLAC and FFmpeg at their
default level: per subframe the smallest of constant, verbatim, the best fixed
predictor (by the sum of absolute residuals) and LPC up to order 8 from the
Welch-windowed autocorrelation (Levinson-Durbin, order chosen by the
predicted error, 15-bit coefficients); shared low zero bits are removed;
residuals are Rice coded in up to 2^8 partitions (parameter by the sum
estimate). A stereo frame is left/right, left/side, side/right or mid/side,
picked by the order-2 residual sums as FFmpeg picks it. Frames are encoded
on all cores; the output does not depend on the number of cores. *(ADR 1623)*

## Devices

**std.audio.9** — `use std.audio.device` plays and records through a host
program that owns the platform's audio API, as `std.app` does (ADR 0838), so no
AIL code runs on an audio callback. `open() proc.Child ! DeviceError` (or `open_at(cmd)` with a given program) starts the
host (`AIL_AUDIO_HOST`, else the one built under `AIL_ROOT` by
`tools/audio-host/macos/run.sh`, `tools/audio-host/linux/run.sh` or
`tools/audio-host/windows/run.ps1`) and waits for its `ready` line;
`play(mut d, clip)` blocks until the clip has played; `close(move d)` stops the
host. `DeviceError` has `kind` (`enum DeviceKind`: `NoHost`, `Start`, `Version`,
`HostExited`, `Device`, `Protocol`, ADR 1068) and `message`, which is also its
display text. The host speaks one text line per message:
`play RATE CH BASE64`, `rec MS RATE CH`, then `done`, `data RATE CH BASE64` or
`error TEXT`. Built: macOS (AVAudioEngine on CoreAudio), Linux (ALSA, `tools/audio-host/linux/host.c`; `AIL_ALSA_DEVICE` picks the device) and Windows (WASAPI in shared mode, with the engine's sample-rate and channel conversion, so any clip format plays). Where no host is built `open` fails with kind `NoHost`
and a message naming this rule; it never crashes.

**std.audio.10** — `record(mut d, ms, rate, channels) Clip ! DeviceError` records
from the default input. The clip has the rate and channels the device gave,
which may differ from those asked for; `resample` and `to_mono` adapt it.

**std.audio.12** — Streaming output, for video and games. `stream_open(mut d, rate,
channels)` opens one continuous output on the host; `stream_write(mut d, clip)`
queues a chunk (the clip must have the stream's rate and channels; about 20 ms
is a good size) and returns at once with a `StreamStatus`; `stream_status`,
`stream_pause`, `stream_resume` and `stream_flush` do what they say and return
the `StreamStatus` too; `stream_close` returns nothing. `StreamStatus` has `played`, the frames the device has finished, and
`buffered`, the frames queued and not yet played: `played` is the clock to
time video frames to, accurate to one chunk. `stream_flush` drops the queue and
zeroes both counts, for a seek. `stream_write` does not wait for playback and
the host's queue has no limit, so the caller applies back-pressure: write while
`buffered` is under about 200 ms of frames and sleep otherwise. The host protocol adds `open_stream RATE CH`,
`write BASE64`, `clock`, `pause`, `resume`, `flush` and `close_stream`, each
answered by `played N buffered M` (`ok` for open and close). All three hosts
(macOS, Linux, Windows) implement it. A host started with `--null` (or with
`AIL_AUDIO_NULL=1`) streams to a silent device whose clock runs in real time
and stops while paused; `open_null()` starts it that way, so a test or a
machine with no sound card can still stream. *(ADR 0993)*

**std.audio.13** — `stream_write_f32(mut d, clip) StreamStatus ! DeviceError` is
`stream_write` with the samples sent as little-endian 32-bit floats (protocol
`writef BASE64`), so a host whose output is float (macOS) plays them without
rounding to 16 bits; a 16-bit output (the Linux and Windows streams) rounds and
clamps them. Everything else is `stream_write`'s. *(ADR 1620)*

**std.audio.14** — `StreamStatus` also has `routes`, how many times the output
device changed under the stream (headphones plugged in or out, Bluetooth
connected, the default output switched). On a change the host carries on on
the new output, drops what was queued and zeroes `played` and `buffered`, as
`stream_flush` does; a program that sees `routes` rise writes again from where
its own clock had got to. The status line is `played N buffered M routes R`.
The Linux host reports 0: ALSA's `default` follows the user's output itself.
*(ADR 1620)*

**std.audio.15** — Continuous input, for live meters and pitch: `input_open(mut d,
rate, channels) InputInfo ! DeviceError` starts recording from the default
input and gives `struct InputInfo { rate int, channels int, bluetooth bool,
name str }`: the rate and channels the device records at (near those asked
for), whether it is Bluetooth, and its name (`""` where the platform gives
none; Windows for now). `input_read(mut d) audio.Clip ! DeviceError` returns
at once with everything recorded since the last read, as 32-bit floats, so a
24-bit microphone keeps its bits; the clip is empty when nothing new arrived,
and its rate and channels are the device's (they change if the input does).
The host keeps at most 60 seconds unread and drops the oldest. `input_close(mut
d)` stops it; `input_read` after it fails with kind `Device`. The protocol adds
`open_input RATE CH` -> `input RATE CH BT NAME`, `read` -> `dataf RATE CH
[BASE64]` and `close_input` -> `ok`. On the silent device (`open_null`) the
input is silence, as many frames as real time has passed. *(ADR 1620)*

**Planned (no rule ID yet):** a PipeWire host; mixing several
plays in a task off the audio thread; the output's own delay as a number.

## Rejected alternatives

- Callbacks from the audio thread into AIL: break `ffi.decl.3` and risk GC pauses in real time.
- Linking SDL, miniaudio or PortAudio: custom tooling by default (ADR 0009).
- Integer sample clips: float keeps mixing and DSP simple; WAV encode converts.
- A `WavFormat` struct with free bit depth and tag: four kinds cover every file the app and the stores use (ADR 1623).
- libFLAC's Tukey(0.5) window for FLAC LPC: 3 to 10% larger files than Welch on lowpassed music (ADR 1623).
- Planning all four stereo modes per frame: 0.2% smaller, twice the work (ADR 1623).

## Examples

```ail rules=std.audio.1,std.audio.2,std.audio.3,std.audio.4,std.audio.5,std.audio.6,std.audio.7
use std.audio

fn main() !
    t := audio.tone(440.0, 100, 8000, 0.5)
    print(audio.frames(t))
    print(audio.duration_ms(t))
    print(audio.peak(t) > 0.49 and audio.peak(t) <= 0.5)
    s := audio.silence(8000, 1, 50)
    print(audio.frames(s))
    m := audio.mix(t, s)?
    print(audio.frames(m))
    print(audio.frames(audio.concat(t, s)?))
    print(audio.frames(audio.resample(t, 16000)))
    st := audio.Clip(rate: 8000, channels: 2, samples: [0.5, -0.5, 1.0, 0.0])
    print(audio.to_mono(st).samples)
    w := audio.encode_wav(t)
    print(w.len())
    back := audio.decode_wav(w)?
    print(back.rate)
    print(back.channels)
    print(audio.frames(back))
    d := audio.peak(back) - audio.peak(t)
    print(d < 0.001 and d > -0.001)
    bad := audio.decode_wav(b"nope") else err
        print("error: {err}")
        t
    print(audio.frames(bad))
    odd := audio.concat(t, st) else err
        print("error: {err}")
        t
    print(audio.frames(odd))
```

```ail norun rules=std.audio.8,std.audio.9,std.audio.10
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.play(mut d, audio.tone(440.0, 500, 44100, 0.3))?
    heard := device.record(mut d, 1000, 44100, 1)?
    print(audio.peak(heard))
    pcm := audio.to_pcm16(heard)
    print(audio.frames(audio.from_pcm16(pcm, heard.rate, heard.channels)) == audio.frames(heard))
    device.close(move d)
```

```ail rules=std.audio.8,std.audio.9
use std.audio
use std.audio.device

fn main() !
    t := audio.tone(440.0, 20, 8000, 0.5)
    print(audio.to_pcm16(t).len())
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print(err.kind)
        return
    device.close(move c)
```

```ail rules=std.audio.11
use std.audio

fn main() !
    c := audio.decode_flac(b"RIFF") else err
        print("error: {err}")
        return
    print(audio.frames(c))
```

```ail rules=std.audio.7,std.audio.23,std.audio.24
use std.audio
use std.audio.wav

fn main() !
    t := audio.tone(440.0, 10, 48000, 0.5)
    b := wav.encode(t, wav.Kind.Int24)
    print(b.len())
    back := audio.decode_wav(b)?
    print(audio.frames(back) == audio.frames(t))
    print(wav.encode16_dither(t, 1) == wav.encode16_dither(t, 1))
```

```ail rules=std.audio.25,std.audio.26
use std.audio
use std.audio.flac

fn main() !
    t := audio.tone(440.0, 100, 44100, 0.5)
    f := flac.encode(t, 16)?
    print(f.len() < audio.frames(t) * 2)
    back := audio.decode_flac(f)?
    print(audio.frames(back))
    bad := flac.encode(t, 32) else err
        print("error: {err}")
        return
    print(bad.len())
```

```ail norun rules=std.audio.12
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.stream_open(mut d, 8000, 1)?
    chunk := audio.tone(440.0, 20, 8000, 0.3)
    for _ in 0..25
        st := device.stream_write(mut d, chunk)?
        if st.buffered > 800
            print("{st.played} frames played, {st.buffered} queued")
    after := device.stream_flush(mut d)?
    print("{after.played} played after the flush")
    device.stream_close(mut d)?
    device.close(move d)
```

```ail rules=std.audio.12
use std.audio
use std.audio.device

fn main() !
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print("no audio device: {err.kind}")
        return
    device.close(move c)
```

```ail norun rules=std.audio.13,std.audio.14,std.audio.15
use std.audio
use std.audio.device

fn main() !
    mut d := device.open()?
    device.stream_open(mut d, 48000, 2)?
    st := device.stream_write_f32(mut d, audio.tone(440.0, 20, 48000, 0.3))?
    print("{st.played} played, {st.routes} output changes")
    device.stream_close(mut d)?
    mic := device.input_open(mut d, 48000, 1)?
    print("recording from {mic.name} at {mic.rate} Hz")
    heard := device.input_read(mut d)?
    print(audio.peak(heard))
    device.input_close(mut d)?
    device.close(move d)
```

```ail rules=std.audio.13,std.audio.14,std.audio.15
use std.audio.device

fn main() !
    st := device.StreamStatus(played: 960, buffered: 4800)
    print(st.routes)                       # 0: no output change yet
    mic := device.InputInfo(rate: 48000, channels: 1, bluetooth: false, name: "MacBook Air Microphone")
    print("{mic.name} at {mic.rate} Hz")
    c := device.open_at("/nonexistent/ail-audio-host") else err
        print("no audio device: {err.kind}")
        return
    device.close(move c)
```

## Open

Vorbis and MP3 decoders (FLAC is done, ADR 0974); the MP3 encoder (next); spatial audio; f32 sample storage for tokens and speed
once `List[f32]` is native-fast.

# 1620. Float stream writes, output changes and a continuous input on the audio host

- **Status:** Accepted (number provisional)
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library: sound (`std.audio`, ADR 0949, ADR 0993)
- **Spec rules:** std.audio.13, std.audio.14, std.audio.15

## Context

Lyric Studio, ported to AIL, plays its takes and shows a live microphone level
and pitch. Its Swift version played float audio through AVAudioEngine, carried
on when headphones changed, and tapped the microphone continuously at 24 bits.
The audio host (ADR 0949) had only 16-bit writes, lost its stream when the
output changed on macOS, and recorded only in one blocking `rec` call.

## Options considered

### Option A — three additions to the line protocol (chosen)
`writef` (float samples), a `routes` count on the status line, and an input
stream (`open_input`, `read`, `close_input`) whose reads return at once.
- **Pros:** the host stays the only code on an audio thread (ffi.decl.3); each
  host adds a few dozen lines; old programs keep working (`stream_write` and
  `record` are unchanged).
- **Cons:** float samples cost twice the bytes on the pipe (about 0.5 MB/s for
  48 kHz stereo, small next to the pipe's speed).

### Option B — callbacks from the host into AIL
- **Cons:** rejected by ADR 0949 (GC pauses on a real-time thread).

### Option C — let the host replay what it lost on an output change
- **Cons:** the host would keep every written buffer; the program already knows
  where its clock is and can write again from there, as after a seek.

## Decision

`stream_write_f32` sends floats; `StreamStatus.routes` counts output changes,
each of which drops the queue and zeroes the clock like a flush; `input_open`,
`input_read` and `input_close` record continuously as floats, keeping at most a
minute unread.

## Rationale

AI understanding: every new call returns at once with a plain value, and an
output change looks to the program like a flush it can see. Readability: the
names follow `stream_*`. Speed: no AIL code waits on the device.

## Consequences

- A player can recover from headphones being plugged in by re-positioning when
  `routes` rises; a meter reads the input every frame.
- Windows gives no input name yet (`""`); Linux reports `routes` 0.
- The output's own delay (Bluetooth) as a number stays planned; `played` already
  counts what the device has finished on each host.

## Rejected alternatives

- Callbacks (Option B): ADR 0949.
- Host-side replay (Option C): memory on the host for what the program can redo.
- A 24-bit integer input format: floats carry 24 bits exactly and need no new sample type.

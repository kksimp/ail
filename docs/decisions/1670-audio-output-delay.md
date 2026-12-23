# 1670. The audio stream reports the output's own delay

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** `std.audio.device`
- **Spec rules:** std.audio.41, amends std.audio.12 and std.audio.14

## Context

A frame the output has taken is not heard yet: the system's mixer, the device and
above all Bluetooth add a delay. ADR 0993 defined `played` as frames "the device has
finished", which the hosts read differently: macOS counted a chunk when it was heard
(`.dataPlayedBack` waits out the delay), Linux subtracted ALSA's delay, which
includes the device's where the driver knows it, and Windows counted a frame when the
engine took it. A program that lights up a word as it is sung, or that wants to know
how soon a seek is heard, had no number for the delay and no way to tell which host
had counted it.

## Options considered

### Option A: `played` is what has been heard on every host, plus a `delay` field (chosen)
- **Pros:** the clock needs no arithmetic; the field is there for the rest.
- **Cons:** Windows' `played` moves later by the delay.

### Option B: `played` is what the output took, and programs subtract `delay`
- **Pros:** the same number on every host too.
- **Cons:** every program must remember it, and the existing macOS clock would change.

## Decision

`StreamStatus` gets `delay int = 0`, frames at the stream's rate, and the status line
ends ` delay D`. `played` is what has been heard, so frames on their way are in
`buffered`. macOS gives the larger of the player's `outputPresentationLatency` and the
output node's `presentationLatency`; Linux what `snd_pcm_delay` counts beyond ALSA's
buffer; Windows `IAudioClient::GetStreamLatency`, taken off its clock. A line without
`delay`, from an older host, reads as 0.

## Consequences

- Existing programs compile unchanged; on Windows their pictures move onto the sound.
- The delay is what the system reports. Some Bluetooth devices report too little, so
  an app may still offer the user an offset.

## Rejected alternatives

- Option B: it moves the burden to every program and changes the clock most used.
- A separate `stream_delay` call: one more round trip for a number that belongs with
  the clock and changes with the output.

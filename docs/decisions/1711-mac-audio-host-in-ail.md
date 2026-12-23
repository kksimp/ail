# 1711. The macOS audio host is written in AIL, beside the Swift one until it matches

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076), on the designer's wish for as much of his apps in AIL as possible
- **Topic:** 17 — Standard library
- **Spec rules:** [std.audio.9](../spec/std-audio.md)
- **Amends:** [ADR 0949](0949-std-audio.md) (where audio callbacks may run)

## Context

The `std.audio` host for macOS is about 370 lines of Swift on AVAudioEngine. AIL can call C functions, take C
callbacks (ADR 1074) and load Apple's frameworks (ADR 0870), so the host no longer needs another language.

## Options considered

- **Audio Queues, callbacks on the host's own run loop (chosen).** Plain C functions. The callbacks run on the
  main thread when the host serves its run loop, so `ffi.cb.4` holds and no AIL code runs on the audio thread.
- **AVAudioEngine through the Objective-C runtime.** The same engine as the Swift host, but its completion
  handlers are blocks called on other threads, which trap today.
- **AudioUnit render callbacks.** The lowest delay, but the callback is the real-time thread.
- **Keep Swift.** Nothing to write, but the build needs `swiftc`.

## Decision

`tools/audio-host/macos/ail` is the host in AIL. It speaks the Swift host's lines unchanged, so `std.audio.device`
and programs do not change. The Swift host stays the default until the AIL one has matched it on a Mac
(`tools/audio-host/macos/run.sh --check`, which runs `tools/audio-host/check.ail` on both); the switch is a later
change. ADR 0949's "no AIL code runs on an audio callback" now means the real-time audio thread.

Where it differs from the Swift host: `routes` (std.audio.14) rises when the default output device changes, not on
a change of format within one device; `delay` (std.audio.41) is the sum of the device's latency, safety offset,
buffer and stream latency; input restarts when the default input device changes.

## Consequences

The silent device (`--null`) runs on every system, so its streaming and input can be tested without a Mac.
The window host stays in Swift.

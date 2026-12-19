# XXXX. Apps without outside programs: retune, plist, open/reveal/awake lines, swap

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by the music app (Lyric Studio), which the designer wants all AIL
- **Topic:** 17 — Standard library
- **Spec rules:** [std.audio.N-RETUNE](../spec/std-audio.md), [std.plist.1-2](../spec/std-plist.md), [std.app.N-OPEN, N-REVEAL, N-AWAKE](../spec/std-app.md), [std.os.N-SWAP](../spec/17-std.md)
- **Relates to:** [ADR 1576](1576-os-memory.md) (`os.memory`), [ADR 0982](0982-std-app-clipboard-line.md) (the clipboard line)

## Context

The music app's AIL port still ran programs for five jobs: the Rubber Band CLI for
auto-tune, `defaults export` to read the Swift app's settings, `open` / `open -R` /
`xdg-open` for links and Show in Finder, `caffeinate` to keep the Mac awake during a
render queue, and `sysctl vm.swapusage` for its memory guard. Each is a missing std
piece, not app logic.

## Decision

- `std.audio.pitch.retune` (std.audio.N-RETUNE): PSOLA on the `dio` + `stonemask` track,
  formants kept, a map of zeros gives the input back exactly.
- `std.plist` (std.plist.1-2): binary and XML property lists read as `Json`.
- Three `std.app` lines (std.app.N-OPEN, N-REVEAL, N-AWAKE), carried out by the macOS,
  Linux and Windows hosts, so a windowed app opens links, reveals files and holds off
  sleep without a process of its own.
- `os.swap_used()` (std.os.N-SWAP), beside `os.memory()`: `rt.os_swap_used` in
  compiler/rt/native/os_swap.ail.

## Consequences

- Tests: `tests/cases/std_audio_retune`, `std_plist`, `std_app_open`, `std_os_swap`
  (Linux x86-64). The Swift and C# host arms were not compiled in the cloud; the GTK
  host was. The macOS swap arm builds but was not run from the lane.
- A/B of `retune` against Rubber Band 3.3 (R3, formants kept) in the app's auto-tune, on
  a real vocal stem (three 20 s excerpts): about 4x faster, the output closer to the key
  (hard mode: 9-12 cents median off-key against Rubber Band's 21-25) and its spectral
  envelope closer to the input (1.4 dB against 3.4 dB).
- `retune` is for one voice: on chords or a mix its grains sound rough.

## Rejected alternatives

- **A phase vocoder with a formant step** for `retune`: smears consonants and needs an
  envelope estimate per frame; PSOLA keeps each cycle's shape and costs less.
- **`proc` calls to `open`, `caffeinate`, `defaults`** from std: platform programs that a
  sandboxed or minimal system may not have; the host already speaks the platform's API.
- **`os.keep_awake` in the runtime** instead of a host line: on macOS the activity API is
  Foundation (an Objective-C object to hold), which the host already links and the
  runtime does not.

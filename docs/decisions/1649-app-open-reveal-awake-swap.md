# 1649. App lines to open, reveal and keep awake; `os.swap_used()`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); numbers reserved by the designer; asked for by the music app (Lyric Studio)
- **Topic:** 17 — Standard library
- **Spec rules:** [std.app.47, std.app.48, std.app.49](../spec/std-app.md), [std.os.9](../spec/17-std.md)
- **Relates to:** [ADR 0982](0982-std-app-clipboard-line.md) (the clipboard line), [ADR 1576](1576-os-memory.md) (`os.memory`)

## Context

The music app ran `open`, `open -R` and `xdg-open` for links and Show in Finder,
`caffeinate` to keep the Mac awake during a render queue, and `sysctl vm.swapusage` for its
memory guard. `os.memory()` is physical memory only.

## Decision

- Three `std.app` lines, done by the macOS, Linux and Windows hosts, which already speak the
  platform's API: `open_url` (std.app.47), `reveal` (std.app.48), `keep_awake` (std.app.49;
  macOS `beginActivity(.idleSystemSleepDisabled)`, a logind `sleep:idle` inhibitor,
  `SetThreadExecutionState`). A host that cannot ignores the line, as any unknown line.
- `os.swap_used() int` (std.os.9): swap in use in bytes, 0 when none or unknown;
  `rt.os_swap_used` in compiler/rt/native/os_swap.ail. Capability `env`, as `os.memory`.

## Consequences

- Tests: `tests/cases/std_app_open`, `std_os_swap` (Linux x86-64). The GTK host compiles;
  the Swift and C# arms and the macOS and Windows swap arms were not built in the cloud.
- `keep_awake` needs a window host; a program without one keeps the computer awake itself.

## Rejected alternatives

- **`proc` calls to `open`, `caffeinate`, `sysctl` from std**: platform programs a minimal
  system may lack, and a process per call.
- **`os.keep_awake` in the runtime**: on macOS the activity is a Foundation object the host
  already links and the runtime does not.

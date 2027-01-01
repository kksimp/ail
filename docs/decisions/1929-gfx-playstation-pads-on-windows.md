# 1929. The Windows host reads PlayStation pads with raw input

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx
- **Spec rules:** std.gfx.11, std.gfx.17 ([std-gfx.md](../spec/std-gfx.md))
- **Amends:** [ADR 1911](1911-gamepad-kind-and-rumble.md)

## Context

The Windows host read pads with XInput only, which does not show a DualShock 4 or a DualSense, while the macOS and
Linux hosts read them (issue 3325).

## Decision

The host takes the input reports of Sony's pads (vendor 054C) from raw input, which the `csc.exe` of every Windows can
call. They follow XInput's pads in the numbering, have the same buttons (Cross, Circle, Square and Triangle are `A`,
`B`, `X` and `Y`), sticks, dead zones and triggers, and their kind is `PlayStation`.

## Rejected

- **`Windows.Gaming.Input`**: a WinRT interface, which the .NET Framework's compiler does not reach without an SDK.
- **Every HID gamepad**: buttons and axes differ by maker, so each needs its own table.
- **Opening the device and reading it directly**: more code than raw input for the same reports.

## Consequences

- No rumble for PlayStation pads on Windows yet.
- A program that is run where another tool also presents the pad as an Xbox pad (Steam Input, DS4Windows without hiding
  the device) sees it twice; the XInput one comes first.
- The report layouts are checked with sample reports (`tools/app-host/windows/pad-check.ps1`), not yet with a pad.

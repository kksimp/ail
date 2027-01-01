# 1911. Say which kind of gamepad it is, and let it rumble

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx
- **Spec rules:** std.gfx.17

## Context

A game shows button names on the screen, which are wrong for a PlayStation or
Nintendo pad, and it cannot shake a pad (issue #3326). Hosts send a pad's state
as seven comma-separated parts, and programs already built drop a `pad` event
with any other number of parts.

## Options considered

### Option A — a `pad` event of its own for the kind, rumble asked of a frame (chosen)
- **Pros:** programs already built and hosts already shipped keep working; no new event kind; no global state.
- **Cons:** a program that parses `pad` texts itself must skip `kind,NAME`; rumble is asked from `draw`, not `update`.

### Option B — an eighth part in the state
- **Cons:** programs already built drop every state.

### Option C — `gfx.rumble(n, low, high, ms)` that prints the line
- **Cons:** writes to standard output in a test or a program with no host.

## Decision

`Pad.kind` (`PadKind`), sent by the host as the event text `kind,NAME` before a
pad's first state, and `gfx.rumble(f, n, low, high, ms)`, held in
`Frame.rumbles` and sent to the host after the frame.

## Rationale

Nothing already built changes behaviour, and what a frame asks for can be read
in a test.

## Consequences

- `std.app` canvas programs do not get rumble from this; pads there are issue #2991.
- Linux needs write access to the device to rumble; without it the pad still reads.
- Windows says `Xbox`, as XInput shows only those pads (issue #3325; since [ADR 1929](1929-gfx-playstation-pads-on-windows.md) it reads PlayStation pads too).

## Rejected alternatives

Options B and C, for the reasons above.

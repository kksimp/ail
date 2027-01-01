# 1924. Gamepads for app windows with no std.gfx surface

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.app
- **Spec rules:** std.app.59

## Context

The hosts read gamepads only with each drawn `std.gfx` surface frame, so a
`std.app` canvas game gets no `pad` events (issue #2991).

## Options considered

### Option A — a flag the app gives with each view (chosen)
- **Pros:** like `hover`; apps that do not ask pay nothing; no new event.
- **Cons:** a timer in the host while the app asks.

### Option B — read pads for every app
- **Cons:** every window polls 60 times a second.

## Decision

`App.pads`; while it is `true` the host polls and sends the `pad` events of
std.gfx.11 and std.gfx.17.

## Rationale

It reuses `gfx.next_input`, and costs nothing where no pad is wanted.

## Consequences

- Rumble and kind work as for std.gfx windows (ADR 1911).
- PlayStation pads on Windows stay unseen (issue #3325).

## Rejected alternatives

Option B, for its cost to every app.

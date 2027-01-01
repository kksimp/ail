# 1923. Hold and hide the pointer for a camera the mouse turns

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.app and std.gfx
- **Spec rules:** std.app.58, std.gfx.18

## Context

`move` events carry positions, so a first-person camera stops turning at the
window's edge (issue #3004).

## Options considered

### Option A — a flag the app gives with each view, movement on `move` (chosen)
- **Pros:** like `hover` and `fullscreen`; no new event kind; `dx` and `dy` already exist; a program cannot keep the pointer after the window loses the keyboard.
- **Cons:** one hold for the window, over its first canvas.

### Option B — take and let go as commands
- **Cons:** the program's state and the host's can differ after the host lets go by itself.

## Decision

`App.hold_pointer` and `Game.hold_pointer`; a held pointer's movement comes as
`move` events with `dx` and `dy`, and `gfx.Input.dx` and `.dy` sum them per frame.

## Rationale

The same pattern as the other things a window is asked for, and testable with
events alone.

## Consequences

- The Linux host holds only on X11. Wayland needs the pointer-constraints and
  relative-pointer protocols, which GTK 3 does not offer to the host.
- A host built before it ignores the flag.

## Rejected alternatives

Option B, for the reason above.

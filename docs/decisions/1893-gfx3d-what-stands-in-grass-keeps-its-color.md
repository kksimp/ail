# ADR 1893: what stands on the ground under grass keeps its color

- Status: Accepted
- Date: 2026-12-29
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.115
- Amends: [ADR 1822](1822-gfx3d-ground-under-grass.md)

## Context

A field of grass colors the ground it grows on in the shader of everything
that is drawn: each pixel asks whether it lies on a field's ground. In a game's
walk through grass at 1080p on an M2 that took 1.08 ms from picture to
picture. Half of it, 0.53 ms, went to leaves and people, which are no ground:
all they got from it was a dark, greenish hem in their lowest 0.3 units.

## Decision

A cut-out (`cutoff` over 0) and an item that is drawn by its mesh's bones are
not colored (`Instance.stands`). Everything else is, as before: the ground,
stones, walls, posts, marks that lie on the ground, and all of these while they
fade or are see-through, so that nothing changes color when a fade starts.

On Metal what bends and what is cut out has pipelines without that code. Solid
items that fade shared the cut-outs' pipeline; in a scene with such a field
they have their own. On Vulkan what bends has pipelines without the code, and
the shader of cut-outs asks the cut-off.

The look was chosen from pictures of both ways: the hem of leaves and people
goes, solid things keep theirs. The human designer has not seen it yet. The rule
is one commit of its own, so that it can be taken back alone.

## Consequences

- In that walk a picture takes 6.05 ms in place of 6.54, and 5.48 with grounds
  left alone: the ground under grass costs 0.57 ms in place of 1.07.
- The feet of people and the lowest leaves of bushes are no longer darker.
  With the default grass, which hides them, 0.07% of a picture's pixels change
  by more than 8 of 255; in short grass it shows from close by.
- A scene whose fields leave the ground alone draws as before.
- Vulkan took a solid item that fades for a cut-out in rain and snow, so it
  lost its wet film and its puddles while it faded. It now asks the cut-off
  without the fade, as the other two do.

## Rejected alternatives

- **Leaving out only what is wholly above the ground**: the same picture, but
  the program would compare each item with each field's heights in every
  picture, and people and bushes stand on the ground anyway.
- **A setting for each item**: one more thing to know, and nobody asked for
  the hem.

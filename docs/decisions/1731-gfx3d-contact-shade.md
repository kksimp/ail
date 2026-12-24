# 1731. A tighter second ring of ambient occlusion: the contact shade

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.61 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1713](1713-gfx3d-ambient-occlusion.md)

## Context

Ambient occlusion (std.gfx3d.45) has one radius. A wide one gives the soft shade under a table and in a room's
corners, but spread that thin it leaves almost nothing in the last few centimetres where a crate, a ball or a post
meets the ground, so things look as if they float, most of all where the sun's shadow does not reach. A narrow radius
seats things and loses the soft shade. A scene needs both.

## Decision

`Occlusion.contact float = 0.0`. Above 0 the occlusion pass takes a second ring of the same 16 turned places at a
quarter of `radius` (`CONTACT_SHARE`), with `contact` as its strength, and adds its shade to the first ring's. Same
depth picture, same pass, same blur; no new pass and no new picture. The fragment shader branches on `contact`, so at
0 nothing is paid. No new syntax.

The quarter is fixed: one number to set, and the two rings stay well apart for every `radius`. The values travel in
floats 20 and 21 of the occlusion block, which were unused.

## Alternatives

- **March a ray towards the sun through the depth picture per pixel** (screen-space contact shadows). Sharp and
  directional; it belongs in the lit pass, which on these renderers has no depth picture to read while it draws
  (forward rendering, multisampled), so it needs a depth pre-pass over the whole scene: far over the budget of a
  20,000-item world. It would also do nothing in shade, where things float most. Rejected.
- **A second `Occlusion` on the scene.** Two full passes with two blurs for what one pass can do. Rejected.
- **A free second radius.** One more number per scene with no use seen for it; `CONTACT_SHARE` can become a field
  later without breaking programs. Left out.
- **More strength on the one ring.** Darkens the wide shade as much as the contact line. Rejected.

## Consequences

- With `contact` above 0 the occlusion pass samples the depth 32 times a pixel instead of 16. The pass's cost is by
  pixels, not by items.
- The tight ring follows the first ring's limits: it fades out where a quarter of `radius` covers under 6 pixels,
  so far things lose the contact shade before the wide one.
- Like all of this pass it shades ambient and direct light alike.

# ADR 1819: the soft edge of a cut-out, for hair

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.113

## Context

Hair is drawn as sheets with a picture of strands, cut out by the picture's
alpha (std.gfx3d.25). A cut-out's edge is one pixel wide (std.gfx3d.47), so
close to the eye strands end in hard points and thin hairs break into
dashes. Issue 3210 asks for soft edges close by, and the designer for a far
form that costs what the plain cut-out does: "a character that is 1 meter
away should have really nice hair. but a character off in the distance?
their hair should be visible but doesn't need every strand perfect".

## Decision

1. **A second draw of the pixels the cutoff leaves out.** The item stays a
   solid cut-out that writes depth. After every other item it is drawn once
   more: a pixel with alpha under the cutoff is laid over what is behind by
   `alpha / cutoff`, where nothing nearer was drawn, and writes no depth.
   The solid parts of all hair are in the depth by then, so the edge of a
   near strand over a far strand is right, and so is a far edge behind a
   near solid part.
2. **Asked for by a finish.** `Finish.fringe` (0 to 1) turns it on for the
   items that name the finish, and `finish_share` fades it with the
   distance as it does skin and cloth ([ADR 1800](1800-gfx3d-finishes.md)).
   Far away nothing is drawn twice and the picture is the plain cut-out's
   to the bit.
3. **Furthest item first, no order within an item.** The second draws are
   in the order of the see-through items. Two soft edges of one item blend
   in the mesh's order; close pictures of three crossing layers, from the
   front and against the light, show no halo from it.
4. **The edge pixel's spare samples.** On a GPU the first draw covers only
   some samples of a pixel on the solid part's edge. The second draw is
   tested for nearer-than, not for equal, so it fills exactly the samples
   left; without it a line of background showed between the solid part and
   its soft edge.
5. **A helper for the picture.** `spread_color` gives the see-through
   pixels the color beside them. `add_texture` is not changed, so no
   picture a game already has is drawn differently.
6. **One float a finish.** The fringe is the sixth float of the finish in
   the frame's block, one of the three kept spare. The effect is the
   finishes' bit.

## Rejected alternatives

- **More levels of coverage from the picture's alpha** (alpha to coverage
  over a wider band). No second draw and no order to get wrong, but four
  samples give five levels: a soft edge several pixels wide shows them as
  bands.
- **Sorted, blended hair** (every strand see-through, back to front).
  Sheets of hair cross, so no order of items or triangles is right, and
  nothing would write depth for what is drawn later.
- **Blending weighted by depth, or lists of layers a pixel.** More
  pictures to draw into and to read; the M2 is the machine to plan for.
- **Changing `add_texture` to spread color itself.** Every picture with
  see-through pixels would change in its smaller copies.
- **Throwing holes away before the light on Vulkan as well**, for every
  cut-out. Built and timed on 2026-12-28: an RTX 3070 at 2560x1440 gains
  nothing with leaves, grass cards, fences or hair (1.34 ms before and after),
  and every later look at a neighbouring pixel would have to come before that
  point. Only software Vulkan got faster.

## Consequences

- Close hair is shaded twice where its alpha is between 0 and the cutoff
  or on the solid part's edge; a pixel all inside the solid part, or with
  alpha 0, is thrown away in the second draw (on Metal before it is lit).
- A sheet seen nearly edge-on, whose alpha averages to under the cutoff, is
  a haze where the plain cut-out shows dashes.
- The second draw's pipelines are made in the first frame that needs them.

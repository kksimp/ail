# ADR 1818: an item's opt-out from the shade of the corners

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.112, std.gfx3d.90

## Context

Ambient occlusion (ADR 1713) darkens every solid pixel by the depths around
it. A game found three things it spoils (issue 3304): the top of a white
lampshade goes grey though it is lit from inside, cards of hair darken and
speckle because each card stands in front of the next, and so do the leaves
of a plant. The shade is right for the table under the lampshade and for the
neck under the hair, so only the item itself must be left out.

## Decision

`Instance.shade bool = true`. With `shade: false` the item takes none of
that shade and no contact shadow of the sun; it still gives both, and
everything else about it is unchanged.

- The item is drawn with the solid items, so it is in every depth the frame
  keeps. `Scene.draw_order` puts such items last among the solid ones, and
  `Scene.batches` keeps them in runs of their own.
- The CPU's renderer keeps the depths from before the first such item and
  does not darken a pixel where the frame is nearer than that.
- A GPU lays the shade over the frame as before and then draws these items
  once more over their own pixels, with the same pipeline and the same
  records, so the colors are the same to the bit. No new depth is written.
  Metal uses a depth state of its own (at most the frame's depth). Vulkan has
  the depth test in the pipeline, so it asks the viewport for depths
  `UNSHADED_NEARER` nearer, four of the smallest steps a 32-bit depth near 1
  holds, and the pipeline's own test passes. At 500 m with the near plane at
  0.1 that is 0.6 m, the same order as what the depths can tell apart there.
- The redraw comes before the light of the air and the lamps' halos, which
  therefore lie over the item as over everything else. On Vulkan that takes
  the main render pass up once more in a frame that has such items.
- Nothing is done for a scene with no such item or no `occlusion`.

Contact shadows (ADR 1801) are worked out in the lit shader, so there the
item must say it itself. Its record has no free float, but its color's fourth
float, the ambient light and the glow together, is never far under 0: it is
held to -0.5 or more, and an item with `shade: false` sends -1 less that. A
shader takes `max(v, -1 - v)` for the light, one instruction, and skips the
walk where `v` is -1 or under. (The sign of the record's last float, the
glow alone, was looked at first: the fragment shader does not get that
float, and the color's fourth it has already.)

## Consequences

- An item with `shade: false` is shaded twice by the lit shader where it is
  in sight. That is the cost of the opt-out and is paid by those items only.
- Of a solid item with `shade: false` and one with `shade: true` at exactly
  one depth, the second shows whatever their order in `Scene.items`.
- An item cannot yet stop giving the shade: hair still darkens the neck.
  That needs the item kept out of the depths the shade reads, which the
  cut-outs' depth pass decides; it follows with the hair work.

## Rejected alternatives

- **Draw the item after the shade only.** The first plan. It would have left
  the item out of the depths kept at that point, which depth of field, the
  frame mirrored in the next, veils and a scaler read: a hole or a ghost
  where the item is.
- **A mask in the picture of shares.** The shares are smoothed over 4 by 4
  pixels and are one value a pixel, so a mask there leaves a light or dark
  rim around the item where a pixel is part item and part table.
- **A second set of pipelines with a less-or-equal test for Vulkan.** Every
  lit, bent, layered and painted pipeline would be made twice. The viewport's
  depth range gives the same with the pipelines there are.
- **A larger step nearer (a millionth).** Safe against rounding, but 2.5 m at
  500 m: an item just behind a far wall would show through it.
- **A switch in `Occlusion` for kinds of item.** A scene knows which lamp is
  lit from inside; a rule by kind (all cut-outs, all that glow) guesses.

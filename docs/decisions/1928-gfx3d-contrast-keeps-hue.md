# 1928. Contrast that keeps the hue

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.76 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1751](1751-gfx3d-colour-grading.md)

## Context

`Look.contrast` pushes red, green and blue each from the middle. In shade, where all three lie under a half, the
smallest falls by the largest share, so the color gets stronger and shifts: skin, wood and brick turn orange. The
Living Chronicle found it and sent a repair that it uses: one factor for the three colors, from the pixel's brightness.

## Decision

`Look.keep_hue`, false by default. With it each color is multiplied by
`(line + sqrt(line * line + soft)) / 2 / max(grey, 0.0001)`: `line` is `(grey - 0.5) * contrast + 0.5`, where plain
contrast takes the brightness, and `soft`, `0.3 * max(contrast - 1, 0) * grey * max(1 - grey, 0)`, bends it above
black. The proportions stay. Red over green of a brown in shade (0.30, 0.20, 0.16) at a contrast of 1.2: 1.50 before, 1.86
pushed each for itself, 1.50 kept. The processor, Vulkan and Metal have the same sum. No pass is added.

## Rejected alternatives

- **The line held at 0, with no bend.** The first version of the same repair. Everything darker than the line's zero
  turned wholly black, a front door in the game for one, where plain contrast left its strongest color.

- **The new sum for every look.** It changes the picture of every program that sets a contrast, some of which were tuned
  by eye with the old one, and the stronger colors are what many want of a contrast.
- **A share from 0 to 1 between the two.** Nobody asked for one, and a yes or no says what it does.

## Consequences

Under a contrast below 1 black stays black, where plain contrast lifts it to grey.

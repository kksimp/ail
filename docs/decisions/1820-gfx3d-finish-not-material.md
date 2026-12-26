# ADR 1820: a finish makes no item a material, and skin keeps the lit side

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.89, std.gfx3d.92
- Amends: [ADR 1800](1800-gfx3d-finishes.md), [ADR 1804](1804-gfx3d-skin.md)

## Context

A game tried skin ([ADR 1804](1804-gfx3d-skin.md)) on its real heads before
the change was merged. Three things were wrong:

1. Naming a finish made the item a material ([ADR 1800](1800-gfx3d-finishes.md)).
   Its heads are lit by `shine` and `gloss` with a roughness picture; as
   materials with the default roughness they got a large highlight and
   looked oiled, even with a scatter of next to nothing.
2. Along the shadow that a nose casts on a cheek a ragged red-brown line
   showed. The place asked of the shadow map was moved towards the light
   wherever the surface faced it by less than 0.15, so the shadows of small
   things came and went along the contours of a face.
3. `clamp((c + w) / (1 + w), 0, 1)` is above the cosine everywhere under 1:
   the lit side got brighter and flatter (mean red of a face 117 to 135).

## Decision

1. **A finish leaves the item what it was.** `Instance.material()` is
   `metal` or `rough` set, as before finishes. The record holds the finishes
   with its fourth float, a material's metal or another item's shine
   (`finish_code`): `held + 16 * (finish + 1) + 256 * (finish_over + 1)`,
   with `held` kept under `FINISH_STEP` (16). The red of the roughness
   picture is read for every item that names a finish. A finish with no
   more than `near` set changes no pixel of any item.
2. **The wrap is a tail past the edge, and nothing on the lit side.**
   `skin_wrap(c, w)` is `c` for `c >= w`, 0 for `c <= -w` and
   `(c + w)^2 / (4 * w)` between: it meets the cosine with its slope at `w`
   and falls to nothing with no slope at `-w`. What faces the light by `w`
   or more is lit exactly as without, and a `scatter` near 0 is the plain
   picture.
3. **The place is moved only where it faces away.** The shadow map is asked
   at the place moved towards the light by `thick * max(-c, 0)`: the chord
   of a ball `thick` across, which is what the thing itself puts in the
   light's way there. Where the surface faces the light the place asked is
   the plain light's, so the wrapped light has the same shadow edges as the
   plain light and adds no line. `SKIN_MARGIN` is gone.
4. **Advice.** With the new curve a scatter needs to be larger than before
   for the same red at the edge (`w / 4` there, against `w / (1 + w)`):
   `0x7a3320` to start with for skin; on a game's heads `0x99402a` was a
   little strong in full shade and `0x591f0f` faint.

## Rejected alternatives

- **Keep the item a material and copy `shine` and `gloss` into it.** The two
  models have different highlights; a face would still change when a finish
  is named.
- **Scale the old curve so that `c = 1` stays 1.** It already does; the
  brightening is everywhere between. Any curve of the form
  `(c + w) / (1 + w)` lifts the whole lit side.
- **A softened second shadow lookup for the wrapped light.** More taps on
  every lit pixel of a face, and the line came from where the place was
  asked, not from the map's steps.
- **Two code steps, 2 for materials and 16 for the rest.** Two ways to read
  one float in every shader for no gain: a metal fits under 16 too.

## Consequences

- An item's `shine` at 16 or more is cut to just under 16 in a scene with
  finishes.
- A float holds `shine + 16 * k` to about 0.0002 at the largest `k`.
- The red at the edge is weaker for the same `scatter` than in ADR 1804's
  first form; games that tried it choose their color again.

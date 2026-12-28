# ADR 1811: two tone curves that mix the channels, AgX and Khronos Neutral

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.100, std.gfx3d.39

## Context

The three tones of `Grade` (ADR 1692) fit red, green and blue each by itself.
A strong red lamp then ends in 255, 0, 0 however bright it gets, a fire is a
flat orange patch, and the filmic tone shifts the colors a game's artist
picked. Issue 3461 asks for the two curves most engines now offer.

## Decision

`Tone.AgX` and `Tone.Neutral`, beside the others; `Filmic` stays the default.

- **AgX is written from its idea, with no code or numbers taken**: the
  repository it comes from names no licence. Its matrix is sRGB's primaries
  moved a fifth of the way to white, worked out here, which comes to one dot
  product and one multiply-add. Its curve is a polynomial fitted here to an
  S-shaped curve through the middle grey, over 16.5 powers of 2. It gives
  screen values, so it needs no power at the end.
- **Neutral is ported** from KhronosGroup/ToneMapping (Apache 2.0, notice in
  the files and in NOTICE), written with no branches.
- One effect bit, `EXTRA_CURVES`, holds both: a frame with another tone runs
  the shaders it ran before, to the bit. With the bit a shader still holds
  the old tones and branches on the frame's tone, because the full shaders
  that draw while a set is being made must draw every scene.
- `untoned_color` is the way back, for `mirror_frame`. AgX's uses the curve
  the polynomial was fitted to, which can be turned round exactly.

## Rejected alternatives

- **Taking an AgX shader in circulation.** Each copy leads back to numbers
  with no licence named.
- **A lookup picture.** One more read a pixel and one more binding, for a
  curve that costs six multiply-adds.
- **A bit for each curve.** One more set of shaders to make for a branch on a
  value that is the same over the whole frame.
- **A pass of its own after the frame.** The frame is 8 bits by then.

## Consequences

Fog and the background stay screen colors as given (std.gfx3d.39), so with
`AgX`, which is paler, a fog color may want adjusting. `AgX` never reaches a
full primary; that is its look.

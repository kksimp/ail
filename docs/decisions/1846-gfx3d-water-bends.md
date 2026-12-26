# ADR 1846: water bends and tints what lies under it

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.137, std.gfx3d.69

## Context

Water let the ground show through straight on and in grey (issue 3462). Real
water lifts its bed, breaks a post at the surface, moves what is seen with its
ripples and takes red before blue. It shows most in shallow water by a shore.

## Decision

**Two fields of `Veil`**: `bend` and `under`. Both are off by default, need no
new effect bit (`EXTRA_WATER`) and cost nothing until an item with such a veil
is drawn.

**The bent way is followed, not guessed.** The light's way is worked out from
the normal and the speed in water, put into the picture, and the place where it
meets the ground is found by five halvings against the frame's depths. Taking
the ground to be level instead made the bed jump where it rises to a shore.

**The picture is this frame's opaque items**, copied once before the water is
drawn. The copy that mirrors use is the finished frame before: it holds the
water itself, so water would be seen in water, and it lags. On Metal the copy
is the resolve at the end of a pass that ends there anyway, where the frame has
no corner shade or light in the air.

**A thing before the water does not smear into it**: where a neighboring pixel
lies before the water, no colors are mixed.

**The shader mixes water and ground itself**, as each channel has its own
share, and hands over what the fades leave.

## Rejected alternatives

- **Moving the picture by the ripples' slope alone.** Cheap and common, but
  still water would not bend at all and a post would not break.
- **Drawing the ground a second time**, clipped at the water. Exact, at the
  price of a second pass over everything under water.
- **A lookup in the frame before**, with the camera's movement taken out. It
  holds the water already.

## Consequences

Water behind water, and smoke behind water, is not seen in water that bends.
Such water is somewhat clearer at a flat glance than water without `bend`, as
the bent way through it is shorter; `deep` sets it.

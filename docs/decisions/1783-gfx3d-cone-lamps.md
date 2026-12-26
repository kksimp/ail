# ADR 1783: a cone lamp in std.gfx3d is a point lamp times a share from four floats

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.86

## Context

Every lamp of `Light.points` shines all round. A game asked for lamps that
light a cone, such as a street lamp or a torch (issue 3417, first part): the
same on the three renderers, off by default and free for a scene without
one.

## Decision

`PointLight.towards`, `inner` and `outer`. A lamp with `towards` is the
lamp it was, times a share that depends on the angle between `towards` and
the way from the lamp to the place.

- **Fields of `PointLight`, not a new kind of lamp.** A cone lamp has a
  place, a colour, a strength and a reach like any lamp, counts among the
  same 32, and is sorted, shadowed and haloed with them. One list, one loop.
- **Angles in degrees**, as `camera`'s field of view is.
- **Four floats a lamp**, `PointLight.cone()`: the axis times a scale, and
  an offset, so that a pixel pays one dot product, one clamp and one
  multiplication, and no trigonometry. The share is squared, which gives the
  edge a soft start and end without a `smoothstep`.
- **A lamp without `towards` has `(0, 0, 0, 1)`**, share 1, so a scene that
  mixes both needs no test per lamp.
- **Their own effect bit, `EXTRA_CONES`.** The shaders of a scene without a
  cone do not hold the code, and its picture is the same to the bit.
- **Shadows and halos unchanged.** A cone lamp that casts shadows still has
  its six squares of the map. One square for a cone no wider than 90 degrees
  would be sharper for the same texels; that changes how the map is laid
  out and is left for when a game needs it.

## Rejected alternatives

- **A `SpotLight` type and a second list `Light.spots`:** a second limit, a
  second loop in three shaders and a second order to keep the same on the
  renderers, for a lamp that differs in one factor.
- **A linear fall between the angles:** a visible ring where it starts and
  ends.
- **`smoothstep` between the angles:** three more operations a lamp a
  pixel, and no difference a viewer picks out next to the square.
- **The cone as an angle and a softness (0 to 1):** two angles say what is
  lit in full and what is dark, which is what a level's author measures.
- **Always passing the four floats, with no effect bit:** costs every
  scene with lamps a load and a dot product a lamp a pixel.

## Consequences

- The Vulkan frame block grows by 512 bytes (32 lamps of 16), written each
  frame; Metal's lamp list grows from 32 to 48 bytes a lamp.
- The formula is the common one for cone lamps (the issue names two engines
  that use it); no code was ported.
- Follow-ups: one shadow square for a cone, a halo that follows the cone,
  and more than 32 lamps (the issue's second part).
